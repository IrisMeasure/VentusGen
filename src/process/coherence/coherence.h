//
// Coherence coefficient declarations for the CPSD process.
// Declares make_coh_coeffs, which copies the resolved coherence spec into the
// coefficients the kernel consumes.

#ifndef VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H
#define VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H

#include "base.h"
#include "../../resolver/specs.h"

namespace ventusgen::cpsd {
    // u_hub stays an explicit value (it is the composition root's single hub
    // speed); the profile evaluation supplies u10.
    CohCoeffs make_coh_coeffs(const resolver::CoherenceSpec& spec, real_t u_hub,
                              const resolver::ProfileEvalSpec& eval);
}

#endif // VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H
