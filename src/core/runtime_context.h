// Process the exclusive input parameters that are not present in the original TurbSim.

#ifndef VENTUSGEN_CORE_RUNTIME_CONTEXT_H
#define VENTUSGEN_CORE_RUNTIME_CONTEXT_H

#include "utils.h"
#include "../io/input/input_parameters.h"

namespace ventusgen {
    struct RuntimeContext
    {
        bool ts_compat;
        unsigned int parallelism;
        bool exact_gaussian;
        // Kept as a field (rather than a constant at every use site) so that a
        // future "do not add a hub point" mode stays a one-line change.  It is
        // always true today: the hub point is required for TurbSim-compatible
        // output and for the IEC scaling/coherence bookkeeping, and the
        // `AddHubPoint` input key has been removed on purpose.
        bool add_hub_point;
    };

    inline RuntimeContext get_runtime_context(const VentusOptions& ventus_options)
    {
        // [NoiseMode] is the only input-side knob for the noise construction; the
        // RNG layer still takes the two separate flags below.
        //
        //   "TurbSim"       -> ts_compat = true : unit-modulus random phases
        //                      consumed in point-major order (bit-compatible with
        //                      TurbSim when the RNG and the seed match).
        //   "ExactGaussian" -> exact_gaussian = true : exact complex-Gaussian
        //                      noise (two normals per sample, frequency-major).
        //
        // Anything else falls back to "TurbSim"; an invalid value never reaches
        // here because validate_ventus_options() rejects it as a fatal error.
        const auto noise_mode = utils::as_string(ventus_options.noise_mode);
        const bool exact_gaussian = noise_mode == "exactgaussian";
        return {
            .ts_compat = !exact_gaussian,
            .parallelism = static_cast<unsigned int>(utils::as_int(ventus_options.parallelism)),
            .exact_gaussian = exact_gaussian,
            .add_hub_point = true,
        };
    }
}

#endif // VENTUSGEN_CORE_RUNTIME_CONTEXT_H
