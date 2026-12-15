//
// Application layer: one run of the simulator, from an accepted command line to
// the written output files.
//
// This layer owns the sequencing (input loading, geometry, simulation, output)
// and the lifetime of the runtime objects; the layers below it provide the
// individual steps.

#ifndef VENTUSGEN_APP_RUN_H
#define VENTUSGEN_APP_RUN_H

#include <filesystem>

#include "../cli/cli_options.h"

namespace ventusgen::app {
    // Runs one complete case.  `input_path` is the file chosen from the command
    // line or from the default input file list; `used_default_input` only
    // selects the extra diagnostic line printed before the run starts.  Returns
    // the process exit code: 0 on success, 1 on a fatal status.
    int run(const cli::Options& options, const std::filesystem::path& input_path,
            bool used_default_input);
}

#endif // VENTUSGEN_APP_RUN_H
