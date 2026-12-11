// Command-line option parsing for the VentusGen executable.
//
// Kept out of main.cpp so that the accepted syntax lives in one place and can
// be unit-tested.  The user-facing contract (usage text, exit codes) is echoed
// by help_text()/version_text() below and documented in README.md.
//
// Grammar:
//   VentusGen [option ...] [input-file]
//
// * Options may appear before or after the input file.
// * -h/--help and -V/--version win over everything else: they are answered
//   before the rest of the command line is validated, so a typo elsewhere
//   cannot hide them.
// * At most one positional input file is accepted.
// * Anything else starting with '-' is an unknown option.
// * Exit status: 0 on success (including --help/--version), 1 on any error.

#ifndef VENTUSGEN_CLI_CLI_OPTIONS_H
#define VENTUSGEN_CLI_CLI_OPTIONS_H

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ventusgen::cli {
    // What the program has to do once parsing is done.
    enum class Action {
        run,      // load input_path (or the default input file) and simulate
        help,     // print help_text() and exit 0
        version,  // print version_text() and exit 0
    };

    struct Options {
        Action action{Action::run};
        std::optional<std::filesystem::path> input_path;  // empty: use the default search
        bool generate_toml{false};                        // -g/--generate-toml
    };

    struct ParseResult {
        Options options;
        std::string error;  // empty when parsing succeeded

        [[nodiscard]] bool ok() const { return error.empty(); }
    };

    // Parses argv[1..argc).  Never touches the filesystem and never prints.
    ParseResult parse(int argc, char* const argv[]);

    // Usage text printed by --help (stdout); `program` is normally argv[0].
    std::string help_text(std::string_view program);

    // Version and build information printed by --version (stdout).
    std::string version_text();
}

#endif // VENTUSGEN_CLI_CLI_OPTIONS_H
