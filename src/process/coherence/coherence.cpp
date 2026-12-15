//
// Builds the CPSD coherence coefficients from the resolved spec.
// Model selection, defaults and the SCMod/InCDec overrides happen in the
// resolver; this translation unit only maps the spec onto CohCoeffs.

#include "coherence.h"

namespace ventusgen::cpsd {
    CohCoeffs make_coh_coeffs(const resolver::CoherenceSpec& spec, const real_t u_hub,
                              const resolver::ProfileEvalSpec& eval)
    {
        return {
            .coh_types = spec.coh_types,
            .decrements = spec.decrements,
            .offsets = spec.offsets,
            .coh_exp = spec.coh_exp,
            .u_hub = u_hub,
            .u10 = eval.u10,
        };
    }
}
