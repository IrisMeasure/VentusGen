//
// Application layer: sequences one complete run.

#include "run.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include <fmt/format.h>

#include "../core/app_metrics.h"
#include "../io/input/input.h"
#include "../io/output/output.h"
#include "../process/proc.h"
#include "../resolver/resolve.h"
#include "../rng/rng.h"
#include "../validation/validation.h"

namespace ventusgen::app {
    // Everything one run needs after the input has been resolved and the profile
    // has been evaluated.  prepare_case() returns it by value, so at the call
    // site the specs are read-only from the first line: the derived spec fields
    // (u_hub, grid.frequency, met_flux, reynolds) and the coherence coefficients
    // are already filled in.
    struct PreparedCase
    {
        resolver::ResolvedCase specs;
        std::unique_ptr<profile::Profile> profile;
        grid::GridTopology grid;
        grid::VelocityLayout layout;
        resolver::ProfileEvalSpec eval;
        cpsd::CohCoeffs coh_coeffs;
        grid::SpectralGrid spectral_grid;
        real_t shear {};
    };

    // Builds the grid geometry, resolves the derived spec fields and the
    // coherence coefficients.  A fatal grid constraint is returned as an error;
    // nothing has been simulated at that point.
    static Result<PreparedCase> prepare_case(resolver::ResolvedCase specs,
                                             const InputParameters& input_params,
                                             const UserData& user_data)
    {
        auto profile = profile::make_profile(specs.profile, specs.grid.space, user_data);

        // The profile's hub-height value is the single source of u_hub for the
        // spectral grid, the velocity layout, the coherence and the IEC scaling:
        // evaluate it exactly once.
        specs.u_hub = (*profile)(specs.grid.space.z_hub);
        specs.grid.frequency = resolver::resolve_frequency(
            input_params.turbine_model_specifications, specs.grid.space, specs.u_hub);

        auto grid = grid::make_grid(specs.grid.space);
        // Constraints that need the built grid (see grid_topology.h).
        if (const auto grid_status = grid::check_mann_grid_constraints(specs.model, grid); !grid_status) {
            return Result<PreparedCase>::error(grid_status);
        }

        // u10 and the equivalent power-law exponent need u(z) evaluations, so
        // this spec is built after the profile exists.  The rotor diameter keeps
        // coming from the built grid (the exact quantity the layout uses), not
        // from the resolved min(GridWidth, GridHeight).
        const real_t rotor_diameter = std::min(grid.get_y_side_length(), grid.get_z_side_length());
        const real_t z_top_nominal = specs.grid.space.z_hub + 0.5_r * rotor_diameter;
        const resolver::ProfileEvalSpec eval{
            .u10 = (*profile)(10.0_r),
            .pl_exp_equiv = resolver::cal_pl_exp_equiv(
                specs.u_hub, (*profile)(z_top_nominal), specs.grid.space.z_hub, z_top_nominal),
        };
        auto spectral_grid = grid::make_spectral_grid(specs.grid.frequency);
        auto layout = grid::make_velocity_grid(specs.grid.space, specs.profile, eval, grid, *profile);

        // Coherence coefficients are derived from the resolved model, the profile
        // values and u_hub, so they belong to the preparation step; the synthesis
        // step consumes them as plain data.
        const auto coh_spec = resolver::resolve_coherence(
            input_params.spatial_coherence_parameters, specs.model, specs.iec, specs.met,
            specs.grid.space, specs.u_hub);
        const auto coh_coeffs = cpsd::make_coh_coeffs(coh_spec, specs.u_hub, eval);

        // Slope of the mean profile over the grid, needed by the Reynolds-stress
        // amplitudes.  The layout and grid are the same sources the old
        // computation read; the resolver receives only the value.
        const VectorXr reg_z_velocities = layout.get_velocity(PointType::regular);
        const real_t shear = (reg_z_velocities(grid.get_num_z() - 1) - reg_z_velocities(0)) / grid.get_z_side_length();

        // Flux inputs are only consumed by the smooth-based spectra and by the
        // Reynolds-stress scaling; the IEC family, Mann and none do not resolve
        // them.
        const auto flux_model = specs.model.turb_model;
        const bool consumes_flux = flux_model == TurbModel::nwtcup || flux_model == TurbModel::smooth
            || flux_model == TurbModel::wf_upw || flux_model == TurbModel::wf_07d
            || flux_model == TurbModel::wf_14d || flux_model == TurbModel::usrinp;
        if (consumes_flux) {
            specs.met_flux = resolver::resolve_met_flux(
                input_params.non_iec_meteorological_boundary_conditions, specs.met, specs.model,
                layout.u_ref, layout.z_ref, layout.z_hub);
            // The Reynolds-stress targets reuse the resolved flux and the profile
            // values; only the three sign draws stay in the conditioning step.
            specs.reynolds = resolver::resolve_reynolds(
                input_params.non_iec_meteorological_boundary_conditions, specs.met, *specs.met_flux,
                specs.model, specs.grid.space, specs.u_hub, shear);
        }

        return Result<PreparedCase>::success(PreparedCase{
            .specs = specs,
            .profile = std::move(profile),
            .grid = std::move(grid),
            .layout = std::move(layout),
            .eval = eval,
            .coh_coeffs = coh_coeffs,
            .spectral_grid = std::move(spectral_grid),
            .shear = shear,
        });
    }

    // Synthesizes the field from the prepared specs: spectral/tensor dispatch
    // only.  Statistical and affine conditioning happen in later steps.
    static MatrixXr synthesize_field(const PreparedCase& prepared, const UserData& user_data, RNG& rng)
    {
        MatrixXr vel_ts;

        if (prepared.specs.model.method == Method::cpsd) {
            vel_ts = cpsd::dispatch_spectrum_execution(
               prepared.specs.model, prepared.specs.iec, prepared.specs.met, prepared.specs.met_flux,
               prepared.eval, prepared.specs.grid.space, prepared.specs.user_spectra, user_data,
               prepared.specs.u_hub,
               [&](auto&& spectrum) {
                   return cpsd::cal_wind_series(spectrum, prepared.coh_coeffs, prepared.spectral_grid,
                                                prepared.grid, prepared.layout, rng,
                                                prepared.specs.solver, prepared.specs.rng).unwrap();
               }
           );
        } else {
            const auto tensor_grid = grid::make_tensor_grid(
                prepared.specs.tensor, prepared.spectral_grid, prepared.grid, prepared.specs.u_hub);
            vel_ts = tensor::dispatch_tensor_execution(prepared.specs.model, prepared.specs.tensor, tensor_grid,
            [&](auto&& tensor) {return tensor::cal_wind_series_tensor(tensor, tensor_grid, rng, prepared.specs.solver).unwrap();} );
        }

        return vel_ts;
    }

    // Applies the statistical conditioning (IEC target sigma or Reynolds-stress
    // scaling) to the synthesized field.  The step reports coercions and warnings
    // only; a fatal status terminates the run like every other fatal.
    static void condition_field(const PreparedCase& prepared, RNG& rng_other, MatrixXr& vel_ts)
    {
        StatusAggregator ts_reporter;
        ts_reporter += conditioning::ts_scaling(
            prepared.specs.scaling, prepared.specs.model, prepared.specs.iec, prepared.specs.reynolds,
            prepared.specs.u_hub, prepared.coh_coeffs, prepared.grid, rng_other, vel_ts);
        ts_reporter.pronounce_verdict();
    }

    // The writers read the field through this context.  It is built per write
    // phase, so the pre-affine write cannot see the post-affine values.
    static io::OutputContext output_context(const PreparedCase& prepared, const MatrixXr& vel_ts,
                                            const AppMetrics& app_metric)
    {
        return {prepared.spectral_grid, prepared.grid, prepared.layout, vel_ts,
                prepared.specs.model, prepared.specs.profile, prepared.specs.met,
                prepared.specs.iec, prepared.specs.rng, app_metric};
    }

    // One run in physical order:
    //   read inputs -> resolve specs -> prepare objects and derived values ->
    //   synthesize the field -> statistical conditioning -> write hub outputs ->
    //   affine conditioning (mean, rotation) -> write full-field outputs.
    int run(const cli::Options& options, const std::filesystem::path& input_path,
            const bool used_default_input)
    {
        // Only constructed once a run is certain: the constructor prints the banner
        // and the destructor prints the metrics footer, and neither belongs to a
        // usage error.
        AppMetrics app_metric;
        if (used_default_input) { fmt::print("Using default input file: {}\n", input_path.string()); }

        auto in_mgr = io::InputManager::init(input_path).unwrap();
        if (options.generate_toml) {
            in_mgr.write_converted_toml();
            in_mgr.write_converted_csv();
        }

        const auto parsed_toml = parse_toml(in_mgr.toml).unwrap();
        const auto input_params = load_input_parameters(parsed_toml).unwrap();

        const auto reporter = validation::validate_main_inputs(input_params);
        reporter.pronounce_verdict();

        in_mgr.read_user_files(input_params);
        in_mgr.user_file_reporter.pronounce_verdict();

        const UserData user_data = io::load_user_data(in_mgr.user_str).unwrap();
        const auto user_reporter = validation::validate_user_data(input_params, user_data);
        user_reporter.pronounce_verdict();

        // Single resolution entry: every input-side spec comes from the
        // composition root, so the numbers the run uses and the numbers it
        // reports cannot drift apart.
        StatusAggregator resolver_status;
        auto resolved = resolver::resolve_case(input_params, user_data, resolver_status).unwrap();

        const auto out_mgr = std::move(io::OutputManager::init(resolved.output, in_mgr.abs_input_path)).unwrap();
        out_mgr.init_reporter.pronounce_verdict();

        auto rng = make_rng(resolved.rng);
        // TurbSim keeps a separate "other" RNG state (OtherSt_RandNum) for input-time
        // draws such as the PC_UW/PC_UV/PC_VW signs. Those draws must not advance the
        // field RNG, otherwise the u/w/v realization shifts. Use an independent,
        // identically-seeded stream for them (RANLUX: Ranlux(seed), so the first
        // three uniforms match TurbSim's GetDefaultRS). Philox has no host state, so
        // those CPU-side draws stay on RANLUX when the field RNG is Philox.
        auto rng_other = rng.device_only() ? RNG(RngType::ranlux, rng.seed) : make_rng(resolved.rng);

        // The geometry, the four profile-dependent spec fields and the derived
        // layout are frozen in one object: the rest of the run only reads them.
        auto prepared_case = prepare_case(resolved, input_params, user_data);
        if (!prepared_case) {
            fmt::print(stderr, "Fatal: {}\n", prepared_case.message());
            return 1;
        }
        const auto prepared = std::move(prepared_case).unwrap();

        MatrixXr vel_ts = synthesize_field(prepared, user_data, rng);
        condition_field(prepared, rng_other, vel_ts);

        // The hub outputs are written from the pre-affine field; the full-field
        // formats get the mean and the rotation applied first.
        out_mgr.write_before_affine(output_context(prepared, vel_ts, app_metric));
        conditioning::apply_affine(prepared.layout, vel_ts);
        out_mgr.write(output_context(prepared, vel_ts, app_metric));
        out_mgr.output_reporter.report();

        return 0;
    }
}
