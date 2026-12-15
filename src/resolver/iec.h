//
// IEC input resolution: parse the IEC standard / wind type / turbulence class and
// evaluate the IEC sigma_1.  This is the single home of the IEC derivation; the
// process layer re-exports these names until its call sites consume resolved specs.

#ifndef VENTUSGEN_RESOLVER_IEC_H
#define VENTUSGEN_RESOLVER_IEC_H

#include <optional>
#include <string_view>

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../io/input/input_parameters.h"
#include "specs.h"

namespace ventusgen::resolver {
    inline constexpr real_t cal_ntm_sigma_1(const real_t u_hub, const real_t i_ref) noexcept
    {
        return i_ref * (0.75_r * u_hub + 5.6_r);
    }

    inline constexpr real_t cal_etm_sigma_1(const real_t u_hub, const real_t i_ref,
                                     const real_t u_iec_ave, const real_t c = runtime::default_etm_c) noexcept
    {
        return c * i_ref * (0.072_r * (u_iec_ave / c + 3.0_r) * (u_hub / c - 4.0_r) + 10.0_r);
    }

    inline constexpr real_t cal_ewm_sigma_1(const real_t u_hub) noexcept { return 0.11_r * u_hub; }

    real_t cal_iec_sigma_1(IecStandard standard, int velocity_class,
                           IECTurbClass turb_class, IECWindType wind_type,
                           real_t u_hub, real_t etm_c) noexcept;

    // sigma_1 at u_hub from the resolved classification.  A numeric [IECturbc]
    // short-circuits to ti * u_hub; the class path evaluates the 6-argument IEC
    // formula with the spec's constants.  EWM/xEWM ignore the turbulence class.
    inline real_t cal_iec_sigma_1(const IecSpec& iec, const real_t u_hub) noexcept
    {
        if (iec.turbulence_intensity_frac) {
            return *iec.turbulence_intensity_frac * u_hub;
        }
        return cal_iec_sigma_1(iec.standard, iec.velocity_class, iec.turb_class,
                               iec.wind_type, u_hub, iec.etm_c);
    }

    // Precondition: [IECstandard] is present and valid.  Every caller is an
    // IEC-family model branch (IECKAI, IECVKM, API), whose validator requires it.
    IecStandard get_iec_standard(const Met& met) noexcept;
    IecStandard get_iec_standard(const InputParameters& inputs) noexcept;

    struct IECWind
    {
        int velocity_class {};
        IECWindType wind_type {};
    };

    // Precondition: [IEC_WindType] is present and names a supported wind type.
    // Callers are the IEC-family branches; use try_get_iec_wind where a non-IEC
    // model may legitimately omit the key.
    IECWind get_iec_wind(const Met& met) noexcept;
    IECWind get_iec_wind(const InputParameters& inputs) noexcept;

    // Tolerant variant: nullopt when [IEC_WindType] is absent or not recognised.
    // Models without an IEC wind type fall back to NTM at the call sites.
    std::optional<IECWind> try_get_iec_wind(const Met& met) noexcept;
    std::optional<IECWind> try_get_iec_wind(const InputParameters& inputs) noexcept;
    IECTurbClass get_iec_turb_class(std::string_view turb_c_str) noexcept;
}

#endif // VENTUSGEN_RESOLVER_IEC_H
