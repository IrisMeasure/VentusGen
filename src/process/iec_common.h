//
// IEC common helpers: IECWind, sigma_1 calculators, and IEC wind/turbulence getters.

#ifndef VENTUSGEN_PROCESS_IEC_COMMON_H
#define VENTUSGEN_PROCESS_IEC_COMMON_H

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../io/input/input_parameters.h"

namespace ventusgen {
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


    IecStandard get_iec_standard(const InputParameters& inputs) noexcept;

    struct IECWind
    {
        int velocity_class {};
        IECWindType wind_type {};
    };

    IECWind get_iec_wind(const InputParameters& inputs) noexcept;
    IECTurbClass get_iec_turb_class(std::string_view turb_c_str) noexcept;

}

#endif // VENTUSGEN_PROCESS_IEC_COMMON_H
