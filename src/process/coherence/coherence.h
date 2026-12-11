//
// Coherence coefficient declarations for the CPSD process.
// Declares make_coh_coeffs, which constructs CohCoeffs from input parameters and a profile.

#ifndef VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H
#define VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H

#include "base.h"
#include "../../io/input/input_parameters.h"
#include "../profiles/profiles.h"

namespace ventusgen::cpsd {
    CohCoeffs make_coh_coeffs(const InputParameters& inputs, const profile::Profile& prof);
}

#endif // VENTUSGEN_PROCESS_COHERENCE_COHERENCE_H
