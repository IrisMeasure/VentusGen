#include "cli_options.h"

#include <string>
#include <string_view>

#include <fmt/format.h>

#include "../core/app_metrics.h"

// Injected by CMake (see the top-level CMakeLists.txt).  The fallbacks keep the
// file compilable if it is ever built outside that project.
#ifndef VENTUSGEN_BUILD_TYPE
#define VENTUSGEN_BUILD_TYPE ""
#endif
#ifndef VENTUSGEN_BLAS
#define VENTUSGEN_BLAS "NONE"
#endif

namespace ventusgen::cli {
    namespace {
        [[nodiscard]] std::string_view build_type()
        {
            constexpr std::string_view value = VENTUSGEN_BUILD_TYPE;
            return value.empty() ? std::string_view{"unknown"} : value;
        }

        [[nodiscard]] std::string_view blas_backend()
        {
            constexpr std::string_view value = VENTUSGEN_BLAS;
            return value == "NONE" ? std::string_view{"NONE (Eigen internal)"} : value;
        }

        [[nodiscard]] constexpr std::string_view precision()
        {
#ifdef USE_DOUBLE
            return "double (USE_DOUBLE=on)";
#else
            return "single (USE_DOUBLE=off)";
#endif
        }
    }

    ParseResult parse(int argc, char* const argv[])
    {
        // First pass: -h/--help and -V/--version are answered unconditionally.
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i] != nullptr ? argv[i] : "";
            if (arg == "-h" || arg == "--help") {
                ParseResult result;
                result.options.action = Action::help;
                return result;
            }
            if (arg == "-V" || arg == "--version") {
                ParseResult result;
                result.options.action = Action::version;
                return result;
            }
        }

        // Second pass: the actual work of a normal run.
        ParseResult result;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i] != nullptr ? argv[i] : "";
            if (arg == "-g" || arg == "--generate-toml") {
                result.options.generate_toml = true;
                continue;
            }
            if (!arg.empty() && arg.front() == '-') {
                result.error = fmt::format("unknown option '{}'", arg);
                return result;
            }
            if (result.options.input_path.has_value()) {
                result.error = fmt::format("unexpected argument '{}': the input file was already given as '{}'",
                                           arg, result.options.input_path->string());
                return result;
            }
            result.options.input_path = std::filesystem::path{std::string{arg}};
        }
        return result;
    }

    std::string help_text(std::string_view program)
    {
        return fmt::format(
            "{} {} - wind turbulence field generator (TurbSim-compatible)\n"
            "\n"
            "Usage:\n"
            "  {} [options] [input-file]\n"
            "\n"
            "Arguments:\n"
            "  input-file             Input deck: .toml (native) or .inp (legacy TurbSim).\n"
            "                         When omitted, the first of these files found in the\n"
            "                         current directory is used:\n"
            "                           VentusGen.toml, TurbSim.toml, VentusGen.inp, TurbSim.inp\n"
            "\n"
            "Options:\n"
            "  -g, --generate-toml    Write the converted .toml/.csv input next to the\n"
            "                         input file, then run as usual.\n"
            "  -h, --help             Print this help and exit.\n"
            "  -V, --version          Print version and build information and exit.\n"
            "\n"
            "Exit status:\n"
            "  0                      Success (also for --help and --version).\n"
            "  1                      Usage error, invalid input, or runtime failure.\n"
            "\n"
            "Examples:\n"
            "  {} VentusGen.toml\n"
            "  {} -g legacy_ieckai.inp\n",
            AppMetrics::app_name, AppMetrics::app_version, program, program, program);
    }

    std::string version_text()
    {
        std::string text = fmt::format(
            "{} {}\n"
            "Compiler:  {} {}\n"
            "Build:     {}, {}-bit\n"
            "Precision: {}\n"
            "BLAS:      {}\n",
            AppMetrics::app_name, AppMetrics::app_version, compiler_name(), compiler_version(), build_type(),
            sizeof(void*) * 8, precision(), blas_backend());
#ifdef VENTUSGEN_CUDA_VERSION
        // Injected by CMake for CUDA builds only (nvcc/toolkit version).
        text += "CUDA:      " VENTUSGEN_CUDA_VERSION " (nvcc)\n";
#endif
        text += "RNG:       RANLUX, XOSHIRO256pp";
#ifdef ENABLE_CUDA
        // Philox is a GPU-only backend; do not advertise it on CPU builds.
        text += ", PHILOX";
#endif
        text += "\n"
                "License:   Apache-2.0; Copyright (c) IrisMeasure; derived from NREL TurbSim\n";
        return text;
    }
}
