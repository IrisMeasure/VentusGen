//
// Resolver entry points: input tables in, specs out.  No side effects.

#include "resolve.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <magic_enum/magic_enum.hpp>

#include "../core/constants.h"
#include "../core/utils.h"
#include "../math/funcs.h"
#include "../math/interpolation.h"
#include "derive_met.h"
#include "empirical.h"

namespace ventusgen::resolver {
    ModelSpec resolve_model(const Met& met)
    {
        const TurbModel turb_model = get_turb_model(met);
        return {.turb_model = turb_model, .method = get_srm_method(turb_model)};
    }

    GridSpec resolve_grid(const TurbineSpec& turbine, const Runtime& runtime_options)
    {
        const real_t grid_width = utils::as_real(turbine.grid_width);
        const real_t grid_height = utils::as_real(turbine.grid_height);
        const real_t z_hub = utils::as_real(turbine.hub_ht);
        const int64 num_y = utils::as_int(turbine.num_grid_y);
        const int64 num_z = utils::as_int(turbine.num_grid_z);

        const real_t dy = grid_width / static_cast<real_t>(num_y - 1);
        const real_t dz = grid_height / static_cast<real_t>(num_z - 1);
        const real_t rotor_diameter = std::min(grid_width, grid_height);
        // TurbSim keeps dz = GridHeight/(NumGrid_Z-1), clamps the bottom to
        // Tolerance, then recomputes the actual top as bottom + dz*(NumGrid_Z-1)
        // (TSsubs.f90:1311-1317 and TS_FileIO.f90:4870-4872).
        const real_t nominal_top = z_hub + 0.5_r * rotor_diameter;
        const real_t bottom = std::max(
            nominal_top - dz * static_cast<real_t>(num_z - 1), runtime::ground_tol);
        const real_t top = bottom + dz * static_cast<real_t>(num_z - 1);

        GridSpec::Space space {};
        space.z_hub = z_hub;
        space.z_top = top;
        space.z_bottom = bottom;
        space.dy = dy;
        space.dz = dz;
        space.ny = num_y;
        space.nz = num_z;
        space.left = -0.5_r * grid_width;
        space.right = 0.5_r * grid_width;
        space.rotor_diameter = rotor_diameter;
        space.include_tower = utils::as_bool(runtime_options.wr_adtwr);

        GridSpec spec {};
        spec.space = space;
        return spec;
    }

    GridSpec::Frequency resolve_frequency(const TurbineSpec& turbine, const GridSpec::Space& space,
                                          const real_t u_hub)
    {
        const auto dt = utils::as_real(turbine.time_step);
        const auto analysis_time = utils::as_real(turbine.analysis_time);
        const auto usable_time_opt = utils::as_real_opt(turbine.usable_time);

        GridSpec::Frequency spec {};
        spec.dt = dt;
        spec.analysis_time = analysis_time;
        // A numeric [UsableTime] keeps only a window of the series; without it
        // the whole analysis series is one periodic loop.
        spec.periodic = !usable_time_opt.has_value();
        spec.usable_time = usable_time_opt.value_or(analysis_time);

        if (spec.periodic) {
            int64 temp_n_times = static_cast<int64>(std::ceil(analysis_time / dt));
            temp_n_times = (temp_n_times - 1) / 2 + 1;
            spec.n_out_times = 2 * psf(temp_n_times, 9, false);
            spec.n_times = spec.n_out_times;
        }
        else {
            // grid_width/u_hub is the time the mean flow needs to cross the
            // grid; the output window is extended by that much so the first
            // samples of the usable series are not a transient.
            const real_t grid_width = space.right - space.left;
            spec.n_out_times = static_cast<int64>(std::ceil((spec.usable_time + grid_width / u_hub) / dt));
            int64 temp_n_times = std::max(static_cast<int64>(std::ceil(analysis_time / dt)), spec.n_out_times);
            temp_n_times = (temp_n_times - 1) / 2 + 1;
            spec.n_times = 2 * psf(temp_n_times, 9, false);
        }
        return spec;
    }

    MetSpec resolve_met(const Met& met, const NonIecMet& non_iec, const ModelSpec model)
    {
        const real_t z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(model.turb_model));
        const real_t rich_no = process_rich_no(
            model.turb_model, utils::as_real_opt(non_iec.rich_no).value_or(0.0_r));
        const real_t zeta = cal_zeta_stability(model.turb_model, rich_no);
        const real_t psi_m = cal_psi_m(zeta);
        // [Latitude] has a materialised default and is needed by the .wnd writer
        // for every model, so it is resolved here rather than in the flux step
        // (which only runs for the smooth-based models).
        const real_t latitude = utils::as_real_opt(non_iec.latitude).value_or(runtime::default_latitude);
        return {.z0 = z0, .rich_no = rich_no, .zeta = zeta, .psi_m = psi_m, .latitude = latitude};
    }

    MetFluxSpec resolve_met_flux(const NonIecMet& non_iec, const MetSpec& met_spec, const ModelSpec model,
                                 const real_t u_ref, const real_t z_ref, const real_t z_hub)
    {
        // >= neutral
        const real_t ustar_diab = cal_ustar_diab(u_ref, z_ref, met_spec.z0, met_spec.zeta);
        const real_t default_ustar = cal_ustar(model.turb_model, ustar_diab, met_spec.zeta);
        const real_t ustar = utils::as_real_opt(non_iec.u_star).value_or(default_ustar);

        // < neutral
        const real_t mo_length = cal_mo_length(met_spec.zeta, z_hub);
        const real_t fc = cal_coriolis_param(met_spec.latitude);
        const real_t default_zi = cal_mixing_layer_depth(ustar, ustar_diab, u_ref, z_ref, met_spec.z0, fc);
        const real_t zi = utils::as_real_opt(non_iec.zi).value_or(default_zi);

        return {.ustar = ustar, .zi = zi, .mo_length = mo_length};
    }

    ReynoldsSpec resolve_reynolds(const NonIecMet& non_iec, const MetSpec& met_spec,
                                  const MetFluxSpec& met_flux, const ModelSpec model,
                                  const GridSpec::Space& space, const real_t u_hub, const real_t shear)
    {
        // The amplitude expressions below are the same ones the conditioning
        // step used to evaluate; every amplitude is non-negative and the sign is
        // drawn later, at the same position in the random stream, so this
        // function stays pure.
        const real_t rich_no = met_spec.rich_no;
        const real_t zeta = met_spec.zeta;
        const real_t ustar = met_flux.ustar;
        const real_t z_hub = space.z_hub;

        real_t zeta_ob;
        real_t ustar_ob;
        switch (model.turb_model) {
        case TurbModel::nwtcup: {
            zeta_ob = std::clamp(zeta, -0.5_r, 3.5_r);
            ustar_ob = std::clamp(ustar, 0.2_r, 1.4_r);
            break;
        }
        default: {
            zeta_ob = zeta;
            ustar_ob = ustar;
            break;
        }
        }

        const real_t ustar_ob_sq = ustar_ob * ustar_ob;

        struct PcCalculationCoeffs
        {
            real_t c {};
            real_t u_hub_coeff {};
            real_t rich_no_coeff {};
            real_t zeta_coeff {};
            real_t shear_coeff {};
            real_t ustar_coeff {};
        };

        auto cal_pc = [=](const PcCalculationCoeffs& pc_coeffs) {
            return pc_coeffs.c
                   + pc_coeffs.u_hub_coeff * u_hub
                   + pc_coeffs.rich_no_coeff * rich_no
                   + pc_coeffs.zeta_coeff * zeta_ob
                   + pc_coeffs.shear_coeff * shear
                   + pc_coeffs.ustar_coeff * ustar_ob_sq;
        };

        real_t magnitude_uw = 0.0_r;
        real_t magnitude_uv = 0.0_r;
        real_t magnitude_vw = 0.0_r;
        bool skip_uw = false;
        bool skip_uv = false;
        bool skip_vw = false;

        switch (model.turb_model) {
        case TurbModel::nwtcup: {
            if (z_hub > 47.0_r) { magnitude_uw = cal_pc({0.165, -0.0232, -0.0129, 0.0, -0.758, 1.337}); }
            else if (z_hub >= 26.0_r) { magnitude_uw = cal_pc({0.00279, -0.00139, 0.0, 0.0, 0.179, 1.074}); }
            else { magnitude_uw = cal_pc({-0.1310, 0.0239, 0.0, 0.0, 0.0, 0.556}); }
            magnitude_uw = std::max(magnitude_uw, 0.0_r);

            if (z_hub > 47.0_r) { magnitude_uv = cal_pc({0.669, -0.0300, -0.0911, 0.0, -1.393, 1.421}); }
            else if (z_hub >= 26.0_r) { magnitude_uv = cal_pc({1.521, -0.00635, -0.2200, 0.0, -3.858, 3.214}); }
            else { magnitude_uv = cal_pc({0.462, -0.01400, 0.0, 0.0, 0.0, 1.277}); }
            magnitude_uv = std::max(magnitude_uv, 0.0_r);

            if (z_hub > 47.0_r) { magnitude_vw = cal_pc({0.174, 0.00154, -0.0270, -0.00741, -1.131, 0.380}); }
            else if (z_hub >= 26.0_r) { magnitude_vw = cal_pc({0.120, 0.00283, -0.0227, 0.0, -0.825, 0.306}); }
            else { magnitude_vw = cal_pc({0.0165, 0.00833, 0.0, 0.0, 0.0, 0.224}); }
            magnitude_vw = std::max(magnitude_vw, 0.0_r);
            break;
        }
        case TurbModel::wf_14d: {
            // The sign choice for uw is drawn later; ustar squared is the
            // amplitude of both signs.
            magnitude_uw = ustar_ob_sq;
            magnitude_uv = std::max(cal_pc({0.0430, 0.0, 0.0, 0.0, 0.0, 0.258}), 0.0_r);
            magnitude_vw = std::max(cal_pc({-0.0224, 0.0, 0.0, 0.0, 0.0, 0.159}), 0.0_r);
            break;
        }
        case TurbModel::wf_upw: {
            magnitude_uw = ustar_ob_sq;
            magnitude_uv = std::max(cal_pc({0.0202, 0.0, 0.0, 0.0, -2.461, 0.890}), 0.0_r);
            magnitude_vw = std::max(cal_pc({0.0263, 0.0, 0.0, 0.0, -0.684, 0.273}), 0.0_r);
            break;
        }
        case TurbModel::wf_07d: {
            magnitude_uw = ustar_ob_sq;
            magnitude_uv = std::max(cal_pc({0.5040, 0.0, 0.0, 0.0, 0.0, 0.177}), 0.0_r);
            magnitude_vw = std::max(cal_pc({0.241, 0.0, 0.0, 0.0, 0.0, 0.118}), 0.0_r);
            break;
        }
        case TurbModel::smooth: {
            magnitude_uw = ustar_ob_sq;
            skip_uv = true;
            skip_vw = true;
            break;
        }
        case TurbModel::usrinp: {
            skip_uw = true;
            skip_uv = true;
            skip_vw = true;
            break;
        }
        default: {
            // The composition root only calls this for the models above; keeping
            // the smooth defaults makes the fallback harmless.
            magnitude_uw = ustar_ob_sq;
            skip_uv = true;
            skip_vw = true;
            break;
        }
        }

        auto resolve_pc = [](const TomlPair& member, const real_t default_magnitude,
                             const bool default_skip) {
            ReynoldsSpec::Component component {};
            if (const auto numeric = utils::as_real_opt(member)) {
                component.magnitude = *numeric;
                component.skip = false;
                return component;
            }
            // "NONE" is case-insensitive in the deck; a value that is neither a
            // number nor a string (USRINP does not validate this key) keeps the
            // model default instead of failing on a typed read.
            if (const auto text = utils::as_string_opt(member);
                text && utils::normalize(*text, utils::TextCase::lower) == "none") {
                component.magnitude = 0.0_r;
                component.skip = true;
                return component;
            }
            component.magnitude = default_magnitude;
            component.skip = default_skip;
            component.from_default = true;
            return component;
        };

        return {
            .uw = resolve_pc(non_iec.pc_uw, magnitude_uw, skip_uw),
            .uv = resolve_pc(non_iec.pc_uv, magnitude_uv, skip_uv),
            .vw = resolve_pc(non_iec.pc_vw, magnitude_vw, skip_vw),
        };
    }

    IecSpec resolve_iec(const Met& met)
    {
        IecSpec spec {};
        spec.standard = get_iec_standard(met);
        const IECWind wind = get_iec_wind(met);
        spec.velocity_class = wind.velocity_class;
        spec.wind_type = wind.wind_type;
        // [IECturbc] is either a number (a turbulence intensity in percent) or a
        // class letter; only the letter is a string, so the two reads must not be
        // mixed (utils::as_string asserts on a numeric value).  It may be absent
        // for the EWM family, where the class is not used.
        if (const auto iec_turb_c = utils::as_real_opt(met.iec_turb_c)) {
            spec.turbulence_intensity_frac = *iec_turb_c / 100.0_r;
        }
        else if (const auto turb_c_str = utils::as_string_opt(met.iec_turb_c)) {
            spec.turb_class = get_iec_turb_class(*turb_c_str);
        }
        spec.etm_c = utils::as_real_opt(met.etm_c).value_or(runtime::default_etm_c);
        return spec;
    }

    ProfileSpec resolve_profile(const TurbineSpec& turbine, const Met& met, const ModelSpec model,
                                const MetSpec& met_spec, const std::optional<IecSpec>& iec,
                                const UserProfile& user_profile, const UserData& user_data,
                                const real_t z_hub)
    {
        ProfileSpec spec {};

        // The IECKAI extreme-wind models force the power-law profile before
        // [WindProfileType] is even looked at.  IECKAI is an IEC-family model, so
        // its classification is always present here.
        const bool classed_ewm = model.turb_model == TurbModel::ieckai
            && iec.has_value() && iec->wind_type >= IECWindType::ewm1;
        if (classed_ewm) {
            spec.model = ProfileModel::pl;
        }
        else {
            const auto profile_str = utils::as_string(met.wind_profile_type, utils::TextCase::lower);
            if (const auto opt = magic_enum::enum_cast<ProfileModel>(profile_str)) {
                spec.model = *opt;
            }
            else {
                spec.model = model.turb_model == TurbModel::api ? ProfileModel::api : ProfileModel::pl;
            }
        }

        if (classed_ewm) {
            // xEWM builds the power law from the fixed IEC hub speed, not from
            // (RefHt, URef): neither key is required by validation on this branch.
            real_t u_hub = 37.5_r;
            if (iec->velocity_class == 1) { u_hub = 50.0_r; }
            else if (iec->velocity_class == 2) { u_hub = 42.5_r; }
            if (iec->wind_type == IECWindType::ewm1) { u_hub *= 0.8_r; }
            spec.ref_ht = z_hub;
            spec.u_ref = u_hub;
        }
        else if (spec.model == ProfileModel::usr) {
            // A USR profile may omit [RefHt] unless the turbulence model consumes
            // u_ref, and [URef] is never required: the table supplies the speed at
            // the reference height.  Prepare the table exactly as the profile
            // constructor does (first NumUSRz rows, sorted by height).
            const int64 num_usr_z = utils::as_int(user_profile.num_usr_z);
            const auto sub_df = user_data.profile_df.resized(num_usr_z).sort_s(0);
            const VectorXr usr_z = Eigen::VectorXd::Map(sub_df.col_s(0).data(), num_usr_z).cast<real_t>();
            const VectorXr usr_u = Eigen::VectorXd::Map(sub_df.col_s(1).data(), num_usr_z).cast<real_t>();
            spec.ref_ht = utils::as_real_opt(met.ref_ht).value_or(z_hub);
            spec.u_ref = math::interpolation::linear_interpolate(spec.ref_ht, usr_z, usr_u);
            spec.usr_num_z = num_usr_z;
            spec.usr_std_scale = {
                utils::as_real(user_profile.std_scale1),
                utils::as_real(user_profile.std_scale2),
                utils::as_real(user_profile.std_scale3),
            };
        }
        else {
            // Every other profile is built from (RefHt, URef), which validation
            // requires whenever the profile is not USR and the wind type is not a
            // classed EWM.
            spec.ref_ht = utils::as_real(met.ref_ht);
            spec.u_ref = utils::as_real(met.u_ref);
        }

        // Only the PL and IEC profiles use the exponent.  Its default needs the
        // IEC wind type; for a non-IEC model that key is optional, so it is read
        // tolerantly and only on this branch (missing => NTM).
        if (spec.model == ProfileModel::pl || spec.model == ProfileModel::iec) {
            if (const auto pl_exp = utils::as_real_opt(met.pl_exp)) {
                spec.pl_exp = *pl_exp;
            }
            else {
                std::optional<IecStandard> standard {};
                if (iec) { standard = iec->standard; }
                const IECWindType wind_type = iec
                    ? iec->wind_type
                    : try_get_iec_wind(met).value_or(IECWind{0, IECWindType::ntm}).wind_type;
                spec.pl_exp = get_default_pl_exp(model.turb_model, wind_type, standard, met_spec.rich_no);
            }
        }

        spec.z0 = met_spec.z0;
        spec.psi_m = met_spec.psi_m;
        spec.h_ang = utils::as_real(turbine.h_flow_ang);
        spec.v_ang = utils::as_real(turbine.v_flow_ang);
        return spec;
    }

    namespace
    {
        std::array<CohModel, wind_comps> set_default_coh_models(const TurbModel turb_model)
        {
            switch (turb_model) {
            case TurbModel::ieckai:
            case TurbModel::iecvkm: { return {CohModel::iec, CohModel::none, CohModel::none}; }
            case TurbModel::api: { return {CohModel::api, CohModel::none, CohModel::none}; }
            case TurbModel::usrinp: { return {CohModel::general, CohModel::none, CohModel::none}; }
            case TurbModel::none: { return {CohModel::none, CohModel::none, CohModel::none}; }
            case TurbModel::nwtcup:
            case TurbModel::wf_07d:
            case TurbModel::wf_upw:
            case TurbModel::wf_14d:
            case TurbModel::smooth: { return {CohModel::general, CohModel::general, CohModel::general}; }

            case TurbModel::mann: { return {CohModel::none, CohModel::none, CohModel::none}; }
            }
            return {CohModel::general, CohModel::general, CohModel::general};
        }

        CohDecOffset set_default_dec_offset(const TurbModel turb_model, const std::optional<IecStandard> iec_standard,
                                            const real_t z_hub, const real_t u_hub, const real_t rich_no)
        {
            // Mod: To ensure that the v and w component coherences for the IEC-based spectrum are strictly none,
            // the default offsets for the IEC-based spectrum are also set to `normal_max`.
            std::array decrements{runtime::normal_max, runtime::normal_max, runtime::normal_max};
            std::array offsets{runtime::normal_max, runtime::normal_max, runtime::normal_max};

            switch (turb_model) {
            case TurbModel::ieckai:
            case TurbModel::iecvkm:
            case TurbModel::api:
#ifdef USE_EXPR
            case TurbModel::uexpr:
            case TurbModel::hdexpr:
#endif
            {
                // The IEC-family models always carry an IEC standard (validation);
                // the optional is empty only for the models handled below.
                if (!iec_standard.has_value()) { return {.decrements = decrements, .offsets = offsets}; }
                const IecStandard standard = *iec_standard;
                // Why default decrements and offsets of API spectrum depend on the version of IEC standards in TurbSim?
                // todo: The expr spectra temporarily adopts the default values of the IEC-based spectrum.
                real_t lc;
                if (standard == IecStandard::std1_ed2 || standard == IecStandard::std2_ed3) {
                    lc = 3.5_r * std::min(0.7_r * z_hub, 21.0_r);
                    decrements[0] = 8.8_r;
                }
                else {
                    lc = 8.1_r * std::min(0.7_r * z_hub, 42.0_r);
                    decrements[0] = 12.0_r;
                }
                offsets[0] = 0.12_r / lc;

                return {.decrements = decrements, .offsets = offsets};
            }
            case TurbModel::nwtcup: { return cal_nwtcup_coh_coeffs(z_hub, u_hub, rich_no); }
            case TurbModel::wf_upw: { return cal_wf_upw_coh_coeffs(z_hub, u_hub, rich_no); }
            case TurbModel::wf_07d:
            case TurbModel::wf_14d: { return cal_wf_dw_coh_coeffs(z_hub, u_hub, rich_no); }
            case TurbModel::usrinp: {
                return {
                    // The TurbSim manual says $a_v = a_w = 0.75 * a_u$, however, the TurbSim's code doesn't do this
                    .decrements = {u_hub, runtime::normal_max, runtime::normal_max}, .offsets = {0.0_r, 0.0_r, 0.0_r}
                };
            }
            case TurbModel::smooth: { return {.decrements = {u_hub, 0.75_r * u_hub, 0.75_r * u_hub}, .offsets = {0.0_r, 0.0_r, 0.0_r}}; }
            case TurbModel::none: { return {.decrements = decrements, .offsets = offsets}; }

            case TurbModel::mann: { return {.decrements = decrements, .offsets = offsets}; }
            }
            return {.decrements = decrements, .offsets = offsets};
        }
    }

    CoherenceSpec resolve_coherence(const SpatialCoherence& coherence, const ModelSpec model,
                                    const std::optional<IecSpec>& iec, const MetSpec& met,
                                    const GridSpec::Space& space, const real_t u_hub)
    {
        CoherenceSpec spec {};
        spec.coh_types = set_default_coh_models(model.turb_model);

        auto assign_coh_type = [](const size_t index, const TomlPair& member,
                                  std::array<CohModel, wind_comps>& coh_types) {
            const auto mod_str = utils::as_string(member);
            if (const auto sc_mod = magic_enum::enum_cast<CohModel>(mod_str, magic_enum::case_insensitive);
                sc_mod.has_value()) {
                coh_types[index] = sc_mod.value();
            }
        };

        assign_coh_type(u_comp, coherence.sc_mod1, spec.coh_types);
        assign_coh_type(v_comp, coherence.sc_mod2, spec.coh_types);
        assign_coh_type(w_comp, coherence.sc_mod3, spec.coh_types);

        spec.coh_exp = utils::as_real_opt(coherence.coh_exp).value_or(0.0_r);

        // Only the IEC-family models carry an IecSpec, so only they pass a
        // standard here; for the others the model-specific defaults do not
        // depend on it.
        const std::optional<IecStandard> iec_standard =
            iec ? std::optional<IecStandard>{iec->standard} : std::nullopt;
        // todo: TurbSim API's CohDec also depend on the IEC version.
        auto [decrements, offsets] =
            set_default_dec_offset(model.turb_model, iec_standard, space.z_hub, u_hub, met.rich_no);

        auto assign_coeffs = [](const size_t index, const TomlPair& member, std::array<real_t, wind_comps>& dec,
                                std::array<real_t, wind_comps>& offset) {
            if (const auto member_opt = utils::as_array_opt(member); member_opt.has_value()) {
                dec[index] = member_opt.value()[0];
                offset[index] = member_opt.value()[1];
            }
        };

        assign_coeffs(u_comp, coherence.inc_dec1, decrements, offsets);
        assign_coeffs(v_comp, coherence.inc_dec2, decrements, offsets);
        assign_coeffs(w_comp, coherence.inc_dec3, decrements, offsets);

        spec.decrements = decrements;
        spec.offsets = offsets;
        return spec;
    }

    TensorSpec resolve_tensor(const MannParameters& mann)
    {
        return {
            .ae = utils::as_real(mann.ae),
            .l_scale = utils::as_real(mann.l_scale),
            .gamma = utils::as_real(mann.gamma),
            .sinc_thres = utils::as_real(mann.sinc_thres),
            .aperiodic_x = utils::as_bool(mann.aperiodic_x),
            .aperiodic_y = utils::as_bool(mann.aperiodic_y),
            .aperiodic_z = utils::as_bool(mann.aperiodic_z),
        };
    }

    ScalingSpec resolve_scaling(const Runtime& runtime_options)
    {
        return {.scale_iec = utils::as_int(runtime_options.scale_iec)};
    }

    OutputSpec resolve_output(const Runtime& runtime_options)
    {
        // Deck key -> spec mapping; this is the only place where the writer key
        // names are still needed.
        return {
            .hub_turb_bin = utils::as_bool(runtime_options.wr_bhhtp),
            .hub_turb_dat = utils::as_bool(runtime_options.wr_fhhtp),
            .aerodyn_hh = utils::as_bool(runtime_options.wr_adhh),
            .turbsim_bts = utils::as_bool(runtime_options.wr_adff),
            .bladed_wnd = utils::as_bool(runtime_options.wr_blff),
            .tower = utils::as_bool(runtime_options.wr_adtwr),
            .hawc2 = utils::as_bool(runtime_options.wr_hawcff),
            .formatted_uvw = utils::as_bool(runtime_options.wr_fmtff),
        };
    }

    SolverSpec resolve_solver(const VentusOptions& options)
    {
        return {
            .sparse_llt = utils::as_string(options.extended_method) == "sparsellt",
            .parallelism = static_cast<unsigned int>(utils::as_int(options.parallelism)),
            .sparse_tol = static_cast<real_t>(utils::as_double(options.sparse_tol)),
            .sparse_density = static_cast<real_t>(utils::as_double(options.sparse_density)),
        };
    }

    RngSpec resolve_rng(const Runtime& runtime_options, const VentusOptions& options)
    {
        // [NoiseMode] is the only input-side knob for the noise construction.
        const bool exact_gaussian = utils::as_string(options.noise_mode) == "exactgaussian";
        return {
            .seed = static_cast<std::uint64_t>(utils::as_int(runtime_options.rand_seed)),
            .rng_type = *magic_enum::enum_cast<RngType>(
                utils::as_string(runtime_options.prng, utils::TextCase::lower)),
            .ts_compat = !exact_gaussian,
            .exact_gaussian = exact_gaussian,
        };
    }

    real_t cal_pl_exp_equiv(const real_t u_hub, const real_t u_top, const real_t z_hub,
                            const real_t z_top) noexcept
    {
        if (u_hub > 0.0_r && u_top > 0.0_r && z_top > z_hub) {
            return std::log(u_top / u_hub) / std::log(z_top / z_hub);
        }
        return 0.0_r;
    }

    UserSpectraSpec resolve_user_spectra(const UserSpectra& spectra)
    {
        // [NumUSRf] is required for USRINP by its validator; the scales default to
        // 1.0 and are validated positive.
        return {
            .num_usr_f = utils::as_int(spectra.num_usr_f),
            .scale = {
                utils::as_real(spectra.spec_scale1),
                utils::as_real(spectra.spec_scale2),
                utils::as_real(spectra.spec_scale3),
            },
        };
    }

    Result<ResolvedCase> resolve_case(const InputParameters& inputs, const UserData& user_data,
                                      StatusAggregator& status)
    {
        // Reserved for the coercion warnings once the consumers take the specs.
        (void)status;

        const auto& met = inputs.meteorological_boundary_conditions;
        ResolvedCase resolved {};
        resolved.model = resolve_model(met);
        resolved.grid = resolve_grid(inputs.turbine_model_specifications, inputs.runtime_options);
        resolved.met = resolve_met(met, inputs.non_iec_meteorological_boundary_conditions, resolved.model);

        // Only the IEC-family models read IEC keys (and only their validators
        // guarantee them); a non-IEC model never builds an IecSpec, even when its
        // profile needs the wind type.
        if (is_or_based_on_iec_model(resolved.model.turb_model)) {
            resolved.iec = resolve_iec(met);
        }

        // [NumUSRf]/[SpecScale1/2/3] are validated only for USRINP (G2).
        if (resolved.model.turb_model == TurbModel::usrinp) {
            resolved.user_spectra = resolve_user_spectra(inputs.user_defined_spectra);
        }

        resolved.profile = resolve_profile(inputs.turbine_model_specifications, met, resolved.model,
                                           resolved.met, resolved.iec, inputs.user_defined_profile,
                                           user_data, resolved.grid.space.z_hub);

        // The Mann parameter table is only validated for the Mann model.
        if (resolved.model.turb_model == TurbModel::mann) {
            resolved.tensor = resolve_tensor(inputs.mann_parameters);
        }

        resolved.scaling = resolve_scaling(inputs.runtime_options);
        resolved.output = resolve_output(inputs.runtime_options);
        resolved.solver = resolve_solver(inputs.ventus_options);
        resolved.rng = resolve_rng(inputs.runtime_options, inputs.ventus_options);
        return Result<ResolvedCase>::success(std::move(resolved));
    }
}
