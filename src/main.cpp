#include <filesystem>
#include <string>

#include <fmt/format.h>

#include "app/run.h"
#include "cli/cli_options.h"
#include "core/constants.h"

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

    // The application layer owns the run itself: input loading, geometry,
    // simulation and output.
    return app::run(cli_options, input_path, used_default_input);
}
