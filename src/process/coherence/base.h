// Coherence coefficients and their per-component view.
//
// The coherence model selection and the default decrement/offset pairs are
// resolved in the resolver (CoherenceSpec); this header only defines the data
// the CPSD kernel consumes.

#ifndef VENTUSGEN_PROCESS_COHERENCE_BASE_H
#define VENTUSGEN_PROCESS_COHERENCE_BASE_H

#include <array>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/enums.h"

namespace ventusgen::cpsd {
    struct CohCoeffs
    {
        std::array<CohModel, wind_comps> coh_types{};
        std::array<real_t, wind_comps> decrements{};
        std::array<real_t, wind_comps> offsets{};
        real_t coh_exp{};
        real_t u_hub{};
        real_t u10{};
    };

    struct CompCohCoeffs
    {
        int wind_comp{};
        CohModel coh_type{};
        real_t decrement{};
        real_t offset{};
        real_t coh_exp{};
        real_t u_hub{};
        real_t u10{};

        CompCohCoeffs() = default;

        CompCohCoeffs(const CohCoeffs& coh_coeffs, const int wind_comp) :
            wind_comp(wind_comp), coh_type(coh_coeffs.coh_types[wind_comp]), decrement(coh_coeffs.decrements[wind_comp]),
            offset(coh_coeffs.offsets[wind_comp]), coh_exp(coh_coeffs.coh_exp), u_hub(coh_coeffs.u_hub), u10(coh_coeffs.u10) {}
    };
}

#endif // VENTUSGEN_PROCESS_COHERENCE_BASE_H
