//
// Validation for the IEC von Karman turbulence model (IECVKM).
// Provides validate_iecvkm and helper functions to check the IEC standard,
// wind type, turbulence category, and related warnings.


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {
    static void validate_iecvkm_standard(const Met &met, StatusAggregator& collector)
    {
        // Constraint for the standard
        const auto iec_standard_msg = R"(must be an integer 2 or a string "1-ED2", for [TurbModel] == "IECVKM".
The von Karman model was superseded by the Kaimal model after IEC 61400-1 Ed.3, so the edition has to be given explicitly)";
        collector += validate(met.iec_standard,  VAR.type_eq(2_i64) || VAR.ieq("1-ED2"), iec_standard_msg);
    }

    static void validate_iecvkm_params(const Met &met, StatusAggregator& collector)
    {
        const auto is_std1e2 = when(met.iec_standard, "1-ED2");
        const auto is_std2 = when(met.iec_standard, 2) || when(met.iec_standard, "2");

        // von Karman only allows NTM wind type
        // todo: consider relaxing the restriction
        const auto iec_wind_type_msg =  R"(must be "NTM", for [TurbModel] == "IECVKM")";
        collector += validate(met.iec_wind_type, VAR.ieq("NTM"), iec_wind_type_msg);
        const auto iec_turbc_std1e2_msg = R"(must be "A", "B", or number >= 0, for [TurbModel] == "IECKAI" and [IECstandard] == "1-ED2")";
        collector += validate_if(is_std1e2, met.iec_turb_c, VAR.ione_of({"A", "B"}) || VAR >= 0, iec_turbc_std1e2_msg);
        const auto iec_turbc_std2_msg = R"(must be "A" or number >= 0, for [TurbModel] == "IECVKM")";
        collector += validate_if(is_std2, met.iec_turb_c,  VAR.ieq("A") || VAR >= 0, iec_turbc_std2_msg);
    }

    static void iecvkm_warnings(const Met& met, StatusAggregator& collector)
    {
        // Indicate that the von Karman model has been deprecated by IEC
        // const auto vkm_msg = "von Karman model is not recommended in current IEC standards, i.e., IEC 61400-1:2019, IEC 61400-2:2013, and IEC 61400-3:2019";
        // collector += warn(met.turb_model, VAR.ieq("IECVKM"), vkm_msg);

        // When NTM, warn if iec_turbc == 0
        // todo: this part duplicates IECKAI and should be extracted
        const auto is_ntm = when(met.iec_wind_type, "NTM");
        const auto iec_turbc_eq0_msg = "equals to 0. The generated wind field will be steady (no turbulence).";
        collector += warn_if(is_ntm, met.iec_turb_c, VAR == 0, iec_turbc_eq0_msg);
    }


    void validate_iecvkm(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        validate_iecvkm_standard(met, collector);
        validate_iecvkm_params(met, collector);
        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0_log_profile(met, collector);
        warn_rich_no_force_zero(non_iec_met, collector);
        iecvkm_warnings(met, collector);

    }
}
