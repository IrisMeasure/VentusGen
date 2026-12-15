//
// IEC input resolution: parsing and evaluation moved verbatim from the process layer.
// Formulas must stay identical; this step is a pure move.

#include "iec.h"

#include <charconv>
#include <magic_enum/magic_enum.hpp>

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../core/utils.h"
#include "../io/input/input_parameters.h"

namespace ventusgen::resolver {

    real_t cal_iec_sigma_1(const IecStandard standard, const int velocity_class,
                           const IECTurbClass turb_class, const IECWindType wind_type,
                           const real_t u_hub, const real_t etm_c) noexcept
    {
        if (standard == IecStandard::std2_ed3) {
            constexpr real_t i_15 = 0.18;
            constexpr real_t a = 2.0;
            return i_15 * (15.0_r + a * u_hub) / (a + 1.0_r);
        }

        if (standard == IecStandard::std1_ed2) {
            real_t i_15;
            real_t a;
            switch (turb_class) {
            case IECTurbClass::b: {
                return 0.16_r * (15.0_r + 3.0_r * u_hub) / 4.0_r;
            }
            case IECTurbClass::a: {
                return 0.18_r * (15.0_r + 2.0_r * u_hub) / 3.0_r;
            }
            case IECTurbClass::c:
            case IECTurbClass::a_plus: {
                return runtime::qnan;
            }
            }
        }

        real_t i_ref;
        switch (turb_class) {
        case IECTurbClass::c: {
            i_ref = 0.12;
            break;
        }
        case IECTurbClass::b: {
            i_ref = 0.14;
            break;
        }
        case IECTurbClass::a: {
            i_ref = 0.16;
            break;
        }
        case IECTurbClass::a_plus: {
            i_ref = 0.18;
            break;
        }
        default: {
            i_ref = 0.16;
            break;
        }
        }

        real_t u_iec_ref;
        real_t u_iec_ave;
        switch (velocity_class) {
        case 1: {
            u_iec_ref = 50.0_r;
            u_iec_ave = 10.0_r;
            break;
        }
        case 2: {
            u_iec_ref = 42.5_r;
            u_iec_ave = 8.5_r;
            break;
        }
        case 3: {
            u_iec_ref = 37.5_r;
            u_iec_ave = 7.5_r;
            break;
        }
        default: {
            u_iec_ref = 50.0_r;
            u_iec_ave = 10.0_r;
            break;}
        }


        switch (wind_type) {
        case IECWindType::ntm: { return cal_ntm_sigma_1(u_hub, i_ref); }
        case IECWindType::etm: { return cal_etm_sigma_1(u_hub, i_ref, u_iec_ave, etm_c); }
        case IECWindType::ewm: { return cal_ewm_sigma_1(u_hub); }
        case IECWindType::ewm1: { return cal_ewm_sigma_1(0.8_r * u_iec_ref); }
        case IECWindType::ewm50: { return cal_ewm_sigma_1(u_iec_ref); }
        default: { return runtime::qnan; }
        }
    }

    IecStandard get_iec_standard(const Met& met) noexcept
    {
        IecStandard iec_std;
        if (const auto iec_std_opt = utils::as_int_opt(met.iec_standard)) {
            if (*iec_std_opt == 1) { iec_std = IecStandard::std1_ed4; }
            else if (*iec_std_opt == 2) { iec_std = IecStandard::std2_ed3; }
            else { iec_std = IecStandard::std3_ed1; }
        }
        else {
            const auto iec_std_str = utils::as_string(met.iec_standard, utils::TextCase::lower);
            if (iec_std_str == "1-ed2") { iec_std = IecStandard::std1_ed2; }
            else if (iec_std_str == "1-ed3") { iec_std = IecStandard::std1_ed3; }
            else if (iec_std_str == "1" || iec_std_str == "1-ed4") { iec_std = IecStandard::std1_ed4; }
            else if (iec_std_str == "2") { iec_std = IecStandard::std2_ed3; }
            else { iec_std = IecStandard::std3_ed1; }
        }
        return iec_std;
    }

    IecStandard get_iec_standard(const InputParameters& inputs) noexcept
    {
        return get_iec_standard(inputs.meteorological_boundary_conditions);
    }

    static IECWind parse_iec_wind(const std::string_view classed_wind_type) noexcept
    {
        int velocity_class = 0;

        // If parsing fails, the pointer still points to the beginning; otherwise it advances by one.
        // Only ETM and EWM may start with a digit.
        // In any case, it must point to the beginning of NTM, ETM, or EWM.
        const auto [ptr, ec] = std::from_chars(classed_wind_type.data(),
                                               classed_wind_type.data() + classed_wind_type.size(), velocity_class);
        const auto wind_type = *magic_enum::enum_cast<IECWindType>(utils::normalize(ptr, utils::TextCase::lower));
        return IECWind{ velocity_class, wind_type };
    }

    IECWind get_iec_wind(const Met& met) noexcept
    {
        return parse_iec_wind(utils::as_string(met.iec_wind_type));
    }

    IECWind get_iec_wind(const InputParameters& inputs) noexcept
    {
        return get_iec_wind(inputs.meteorological_boundary_conditions);
    }

    std::optional<IECWind> try_get_iec_wind(const Met& met) noexcept
    {
        const auto classed_wind_type = utils::as_string_opt(met.iec_wind_type);
        if (!classed_wind_type.has_value()) { return std::nullopt; }

        int velocity_class = 0;
        const auto [ptr, ec] = std::from_chars(classed_wind_type->data(),
                                               classed_wind_type->data() + classed_wind_type->size(),
                                               velocity_class);
        const auto wind_type = magic_enum::enum_cast<IECWindType>(utils::normalize(ptr, utils::TextCase::lower));
        if (!wind_type.has_value()) { return std::nullopt; }
        return IECWind{ velocity_class, *wind_type };
    }

    std::optional<IECWind> try_get_iec_wind(const InputParameters& inputs) noexcept
    {
        return try_get_iec_wind(inputs.meteorological_boundary_conditions);
    }

    IECTurbClass get_iec_turb_class(const std::string_view turb_c_str) noexcept
    {
        const auto turb_c_lower = utils::to_lower_copy(turb_c_str);
        if (turb_c_lower == "c") {
            return IECTurbClass::c;
        }
        if (turb_c_lower == "b") {
            return IECTurbClass::b;
        }
        if (turb_c_lower == "a") {
            return IECTurbClass::a;
        }
        return IECTurbClass::a_plus;
    }
}
