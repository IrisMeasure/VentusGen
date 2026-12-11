#include <filesystem>
#include <string>

#include <fmt/format.h>

#include "cli/cli_options.h"
#include "core/app_metrics.h"
#include "core/runtime_context.h"
#include "io/input/input.h"
#include "io/output/output.h"
#include "process/proc.h"
#include "process/srm_method.h"
#include "rng/rng.h"
#include "validation/validation.h"

int main(int argc, char* argv[])
{
    using namespace ventusgen;

    const std::string program = (argc > 0 && argv[0] != nullptr) ? argv[0] : "VentusGen";

    const auto cli_result = cli::parse(argc, argv);
    if (!cli_result.ok()) {
        fmt::print(stderr, "Fatal: {}\nTry '{} --help' for more information.\n", cli_result.error, program);
        return 1;
    }
    const auto& cli_options = cli_result.options;
    if (cli_options.action == cli::Action::help) {
        fmt::print("{}", cli::help_text(program));
        return 0;
    }
    if (cli_options.action == cli::Action::version) {
        fmt::print("{}", cli::version_text());
        return 0;
    }

    std::filesystem::path input_path;
    bool used_default_input = false;
    if (cli_options.input_path.has_value()) {
        input_path = *cli_options.input_path;
    } else {
        std::error_code ec;
        for (const auto name : default_input_files) {
            const std::filesystem::path candidate{name};
            if (std::filesystem::is_regular_file(candidate, ec)) {
                input_path = candidate;
                break;
            }
        }
        if (input_path.empty()) {
            fmt::print(stderr,
                       "Fatal: no input file was given on the command line, and none of the default "
                       "input files was found in the current directory:\n");
            for (const auto name : default_input_files) { fmt::print(stderr, "    {}\n", name); }
            fmt::print(stderr, "\nTry '{} --help' for usage.\n", program);
            return 1;
        }
        used_default_input = true;
    }

    // Only constructed once a run is certain: the constructor prints the banner
    // and the destructor prints the metrics footer, and neither belongs to a
    // usage error.
    AppMetrics app_metric;
    if (used_default_input) { fmt::print("Using default input file: {}\n", input_path.string()); }

    auto in_mgr = io::InputManager::init(input_path).unwrap();
    if (cli_options.generate_toml) {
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

    const auto out_mgr = std::move(io::OutputManager::init(input_params, in_mgr.abs_input_path)).unwrap();
    out_mgr.init_reporter.pronounce_verdict();

    const auto run_ctx = get_runtime_context(input_params.ventus_options);

    auto rng = make_rng(input_params);
    // TurbSim keeps a separate "other" RNG state (OtherSt_RandNum) for input-time
    // draws such as the PC_UW/PC_UV/PC_VW signs. Those draws must not advance the
    // field RNG, otherwise the u/w/v realization shifts. Use an independent,
    // identically-seeded stream for them (RANLUX: Ranlux(seed), so the first
    // three uniforms match TurbSim's GetDefaultRS). Philox has no host state, so
    // those CPU-side draws stay on RANLUX when the field RNG is Philox.
    auto rng_other = rng.device_only() ? RNG(RngType::ranlux, rng.seed) : make_rng(input_params);
    const auto profile = profile::make_profile(input_params, user_data);
    const auto grid = grid::make_grid(input_params);
    // Constraints that need the built grid (see grid_topology.h).
    const auto grid_status = grid::check_mann_grid_constraints(input_params, grid);
    if (grid_status.severity() == Severity::fatal && !grid_status.message().empty()) {
        fmt::print(stderr, "Fatal: {}\n", grid_status.message());
        return 1;
    }
    const auto spectral_grid = grid::make_spectral_grid(input_params, *profile);
    const auto velocity_layout = grid::make_velocity_grid(input_params, grid, *profile);
    const auto coh_coeffs = cpsd::make_coh_coeffs(input_params, *profile);

    const auto method = get_srm_method(input_params);
    MatrixXr vel_ts;

    if (method == Method::cpsd) {
        vel_ts = cpsd::dispatch_spectrum_execution(input_params, *profile, user_data,
           [&](auto&& spec) {
               return cpsd::cal_wind_series(spec, coh_coeffs, spectral_grid, grid, velocity_layout, rng, run_ctx).unwrap();
           }
       );
    } else {
        const auto tensor_grid = grid::make_tensor_grid(input_params, spectral_grid, grid, velocity_layout);
        vel_ts = tensor::dispatch_tensor_execution(input_params, tensor_grid,
        [&](auto&& tensor) {return tensor::cal_wind_series_tensor(tensor, tensor_grid, rng, run_ctx.parallelism).unwrap();} );
    }

    const auto ts_status = conditioning::ts_scaling(input_params, coh_coeffs, grid, velocity_layout, rng_other, vel_ts);
    if (ts_status.severity() != Severity::ok && !ts_status.message().empty()) {
        const auto* label = ts_status.severity() == Severity::fatal ? "Fatal" : "Warning";
        fmt::print(stderr, "{}: {}\n", label, ts_status.message());
    }

    out_mgr.write_before_affine({spectral_grid, grid, velocity_layout, vel_ts, input_params, app_metric});

    conditioning::add_mean(velocity_layout, vel_ts);
    conditioning::add_rotation(velocity_layout, vel_ts);

    out_mgr.write({spectral_grid, grid, velocity_layout, vel_ts, input_params, app_metric});
    out_mgr.output_reporter.report();

    return 0;
}
