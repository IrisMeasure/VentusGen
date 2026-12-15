//
// Validation API for turb_models.
// This file provides validate_api, which checks meteorological boundary
// conditions, non-IEC meteorological boundary conditions and the IEC keys that
// the API model consumes through its IECKAI v/w components.
//

#include <string_view>

#include "base.h"
#include "turb_models.h"
#include "../../core/constants.h"

namespace ventusgen::validation::spec {

    void validate_api(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;
        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0_log_profile(met, collector);
        warn_rich_no_force_zero(non_iec_met, collector);

        // TurbSim 5.0.0 constraints on the IEC keys for [TurbModel] == "API".
        // The API v and w components reuse the IECKAI spectrum, so these keys are
        // consumed even though API is not an IEC 61400-1 model.
        constexpr std::string_view api_standard_msg =
            R"(must be 1, 2, "1", "2", "1-ED2", "1-ED3", or "1-ED4", for [TurbModel] == "API"; )"
            R"(61400-3 admits only "IECKAI")";
        collector += validate(met.iec_standard,
                              VAR.one_of({1, 2}) || VAR.ione_of({"1", "2", "1-ED2", "1-ED3", "1-ED4"}),
                              api_standard_msg);

        const auto is_std2 = when(met.iec_standard, 2) || when(met.iec_standard, "2");
        constexpr std::string_view api_turbc_msg =
            R"(must be "A+", "A", "B", "C", or a non-negative number, for [TurbModel] == "API")";
        collector += validate(met.iec_turb_c, VAR.ione_of(turb_classes) || VAR >= 0, api_turbc_msg);

        constexpr std::string_view api_turbc_std2_msg =
            R"(must be "A" or a numeric turbulence intensity, for [TurbModel] == "API" and [IECstandard] == 2)";
        collector += validate_if(is_std2, met.iec_turb_c, VAR.ieq("A") || VAR >= 0, api_turbc_std2_msg);

        constexpr std::string_view api_wind_type_msg =
            R"(must be "NTM" or an extreme type carrying the wind-turbine class )"
            R"((e.g. "1ETM"), for [TurbModel] == "API")";
        collector += validate(met.iec_wind_type, VAR.ione_of(supported_wind_types), api_wind_type_msg);
    }
}
