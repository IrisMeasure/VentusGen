// Handles the job of mapping turbulence models (IEC, API, etc.)
// to their default coherence models and coefficients (decrements/offsets).
//
// A lot of this is inherited behavior from TurbSim. I try to stick to the manual,
// but where the original code does its own thing, I've added comments to explain why.
//
// Check `set_default_dec_offset` for the actual math and logic per model.

#ifndef VENTUSGEN_PROCESS_COHERENCE_BASE_H
#define VENTUSGEN_PROCESS_COHERENCE_BASE_H

#include "empirical.h"
#include "../../core/aliases.h"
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

    inline std::array<CohModel, wind_comps> set_default_coh_models(const TurbModel turb_model)
    {
        switch (turb_model) {
        case TurbModel::ieckai:
        case TurbModel::iecvkm: { return {CohModel::iec, CohModel::none, CohModel::none}; }
        case TurbModel::api: { return {CohModel::api, CohModel::none, CohModel::none}; }
        case TurbModel::usrinp: { return {CohModel::general, CohModel::none, CohModel::none}; }
        case TurbModel::none: { return {CohModel::none, CohModel::none, CohModel::none}; }
        case TurbModel::nwtcup:
        case TurbModel::wf_07d:
        case TurbModel::wf_upw:
        case TurbModel::wf_14d:
        case TurbModel::smooth: { return {CohModel::general, CohModel::general, CohModel::general}; }

        case TurbModel::mann: { return {CohModel::none, CohModel::none, CohModel::none}; }
        }
        return {CohModel::general, CohModel::general, CohModel::general};
    }

    inline CohDecOffset set_default_dec_offset(const TurbModel turb_model, const IecStandard iec_standard,
                                               const real_t z_hub, const real_t u_hub, const real_t rich_no)
    {
        // Mod: To ensure that the v and w component coherences for the IEC-based spectrum are strictly none,
        // the default offsets for the IEC-based spectrum are also set to `normal_max`.
        std::array decrements{runtime::normal_max, runtime::normal_max, runtime::normal_max};
        std::array offsets{runtime::normal_max, runtime::normal_max, runtime::normal_max};

        switch (turb_model) {
        case TurbModel::ieckai:
        case TurbModel::iecvkm:
        case TurbModel::api:
#ifdef USE_EXPR
        case TurbModel::uexpr:
        case TurbModel::hdexpr:
#endif
        {
            // Why default decrements and offsets of API spectrum depend on the version of IEC standards in TurbSim?
            // todo: The expr spectra temporarily adopts the default values of the IEC-based spectrum.
            real_t lc;
            if (iec_standard == IecStandard::std1_ed2 || iec_standard == IecStandard::std2_ed3) {
                lc = 3.5_r * std::min(0.7_r * z_hub, 21.0_r);
                decrements[0] = 8.8_r;
            }
            else {
                lc = 8.1_r * std::min(0.7_r * z_hub, 42.0_r);
                decrements[0] = 12.0_r;
            }
            offsets[0] = 0.12_r / lc;

            return {.decrements = decrements, .offsets = offsets};
        }
        case TurbModel::nwtcup: { return cal_nwtcup_coh_coeffs(z_hub, u_hub, rich_no); }
        case TurbModel::wf_upw: { return cal_wf_upw_coh_coeffs(z_hub, u_hub, rich_no); }
        case TurbModel::wf_07d:
        case TurbModel::wf_14d: { return cal_wf_dw_coh_coeffs(z_hub, u_hub, rich_no); }
        case TurbModel::usrinp: {
            return {
                // The TurbSim manual says $a_v = a_w = 0.75 * a_u$, however, the TurbSim's code doesn't do this
                .decrements = {u_hub, runtime::normal_max, runtime::normal_max}, .offsets = {0.0_r, 0.0_r, 0.0_r}
            };
        }
        case TurbModel::smooth: { return {.decrements = {u_hub, 0.75_r * u_hub, 0.75_r * u_hub}, .offsets = {0.0_r, 0.0_r, 0.0_r}}; }
        case TurbModel::none: { return {.decrements = decrements, .offsets = offsets}; }

        case TurbModel::mann: { return {.decrements = decrements, .offsets = offsets}; }
        }
        return {.decrements = decrements, .offsets = offsets};
    }
}

#endif // VENTUSGEN_PROCESS_COHERENCE_BASE_H
