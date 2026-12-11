//
// Provides turbulence-model-related helper functions for default power-law
// exponents, roughness lengths, Richardson number processing, stability
// (zeta) calculations, and friction velocity adjustments.

#ifndef VENTUSGEN_PROCESS_SPEC_RELATED_H
#define VENTUSGEN_PROCESS_SPEC_RELATED_H

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../math/funcs.h"

namespace ventusgen {
    inline real_t get_default_pl_exp(const TurbModel turb_model, const IECWindType iec_wind_type, const IecStandard iec_standard, const real_t rich_no)
    {
        switch (turb_model) {
            case TurbModel::wf_upw:
            case TurbModel::nwtcup: {
                return rich_no > 0.0 ? 0.14733 :
                0.087687698_r + 0.059641545_r * std::exp(rich_no / 0.04717783_r);
            }
            case TurbModel::wf_07d:
            case TurbModel::wf_14d: {
                return rich_no > 0.04 ? 0.17903 :
                0.127704032_r + 0.031228952_r * std::exp(rich_no / 0.0805173_r);
            }
            case TurbModel::smooth: { return 0.143; }
            default: {
                // This means that API and None also take this path
                // Default power-law exponent for IEC 61400-3 (Ed.1) input: EWM -> 0.11, everything
                // else (incl. ETM) -> 0.14 by design, matching TurbSim's DefaultPowerLawExp, which
                // reference cases are built against.  EWM must be tested first; an explicit PLExp
                // overrides the default.
                if (iec_wind_type >= IECWindType::ewm) {
                    return 0.11_r;
                }
                if (iec_standard == IecStandard::std3_ed1) {
                    return 0.14_r;
                }
                return 0.20_r;
            }
        }
    }

    inline real_t get_default_z0 (const TurbModel turb_model)
    {
        switch (turb_model) {
            case TurbModel::smooth:       { return 0.010; }
            case TurbModel::wf_upw:       { return 0.018; }
            case TurbModel::nwtcup:       { return 0.021; }
            case TurbModel::wf_07d:       { return 0.233; }
            case TurbModel::wf_14d:       { return 0.064; }
            default:                      { return 0.030; }
        }
    }

    inline real_t process_rich_no(const TurbModel turb_model, const real_t rich_no)
    {
        if (turb_model == TurbModel::ieckai
            || turb_model == TurbModel::iecvkm
            || turb_model == TurbModel::api
            ) {
            return 0.0_r;
            }
        if (turb_model == TurbModel::nwtcup) {
            return std::clamp<real_t>(rich_no, -1.0, 1.0);
        }
        return rich_no;
    }

    inline real_t cal_zeta_stability(const TurbModel turb_model, const real_t rich_no)
    {
        // see Businger, J.A.; Wyngaard, J.C.; Izumi, Y.; Bradley, E.F. (1971).
        // "Flux-Profile Relationships in the Atmospheric Surface Layer."
        // Journal of the Atmospheric Sciences (28); pp.181-189.

        if (turb_model == TurbModel::nwtcup) {
            if (rich_no <= -0.1) {
                return -0.254_r + 1.047_r * rich_no;
            }
            if (rich_no < 0.0) {
                return 10.369_r * rich_no / (1.0_r - 19.393_r * rich_no);
            }
            const real_t coeff = std::min(rich_no, 0.155_r);
            return 2.535_r * coeff / (1.0_r - 6.252_r * coeff);
        }


        if (rich_no <= 0.0) {
            return rich_no;
        }
        if ( rich_no < 0.16667) {
            const real_t temp = rich_no / (1.0_r - 5.0_r * rich_no);
            return std::min(temp, 1.0_r);
        }
        return 1.0_r;
    }

    inline real_t cal_ustar(const TurbModel turb_model, const real_t ustar_diab, const real_t zeta_stability)
    {
        switch (turb_model) {
            case TurbModel::wf_upw: {
                const real_t factor = zeta_stability < 0.0 ? 1.162_r : 0.911_r;
                return factor * pow_comp<2, 3>(ustar_diab);
            }
            case TurbModel::wf_07d:
            case TurbModel::wf_14d: {
                const real_t factor = zeta_stability < 0.0 ? 1.484_r : 1.370_r;
                return factor * pow_comp<2, 3>(ustar_diab);
            }
            case TurbModel::nwtcup: {
                return 0.2716_r + 0.7573_r * std::pow(ustar_diab, 1.2599_r);
            }
            default: {
                return ustar_diab;
            }
        }
    }
}

#endif // VENTUSGEN_PROCESS_SPEC_RELATED_H
