//
// Validation routines for the IECKAI turbulence model, including validate_ieckai and helper functions for IEC standard, wind type, turbulence class, reference height, and URef.


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {
    static void validate_ieckai_standard(const Met &met, StatusAggregator& collector)
    {
        // Constraint on the standard; Mod: supports 1, 2, 3 and their string forms, as well as the string forms of 1-ED2, ED3, ED4
        const auto iec_standard_msg =  R"(must be an integer of 1, 2, 3, or a string of "1", "2", "3", "1-ED2", "1-ED3", "1-ED4", for [TurbModel] == "IECKAI")";
        const auto iec_standard_rule = VAR.one_of({1, 2, 3}) || VAR.ione_of({"1", "2", "3", "1-ED2", "1-ED3", "1-ED4"});
        collector += validate(met.iec_standard, iec_standard_rule, iec_standard_msg);
    }

    static void validate_ieckai_params(const Met &met, StatusAggregator& collector)
    {
        const auto is_std13 = when(met.iec_standard, {1, 3}) || when(met.iec_standard, {"1", "3", "1-ED3", "1-ED4"});
        const auto is_std1e2 = when(met.iec_standard, "1-ED2");
        const auto is_std1e3 = when(met.iec_standard, "1-ED3");
        const auto is_std2 = when(met.iec_standard, 2) || when(met.iec_standard, "2");

        // Constraints on wind type for the latest IEC 61400-1/3
        const auto iec_wind_type_std13_msg_fatal = R"(must be "NTM", "EWM", "xETM", "xEWM1", or "xEWM50", for [TurbModel] == "IECKAI" where x = wind turbine class 1, 2, or 3)";
        collector += validate_if(is_std13, met.iec_wind_type, VAR.ione_of(supported_wind_types) , iec_wind_type_std13_msg_fatal);

        // Constraints on NTM wind type for IEC 61400-1/3
        const auto is_ntm = when(met.iec_wind_type, "NTM");
        const auto is_std13ntm = is_std13 && is_ntm;
        const auto iec_turbc_std13ntm_msg = R"(must be "A+", "A", "B", "C", or number >= 0, for [TurbModel] == "IECKAI", [IECstandard] == 1 or 3, and [IEC_WindType] == "NTM")";
        collector += validate_if(is_std13ntm, met.iec_turb_c, VAR.ione_of(turb_classes) || VAR >= 0, iec_turbc_std13ntm_msg);

        // Constraints on ETM wind type for IEC 61400-1/3
        const auto is_std13etm = is_std13 && when(met.iec_wind_type, classed_etm);
        const auto iec_turbc_std13etm_msg = R"(must be "A+", "A", "B", or "C", for [TurbModel] == "IECKAI", [IECstandard] == 1 or 3, and [IEC_WindType] == "xETM")";
        collector += validate_if(is_std13etm, met.iec_turb_c, VAR.ione_of(turb_classes), iec_turbc_std13etm_msg);
        const auto etmc_msg = R"(must be a number > 0 or "DEFAULT", for [TurbModel] == "IECKAI" and [IEC_WindType] == "xETM")";
        collector += validate_if(is_std13etm, met.etm_c, VAR > 0 || is_default, etmc_msg);

        // IEC 61400-1 Ed2 only supports NTM
        const auto iec_wind_type_std1e2_msg = R"(must be "NTM" for [TurbModel] == "IECKAI" and [IECstandard] == "1-ED2")";
        collector += validate_if(is_std1e2, met.iec_wind_type, VAR.ieq("NTM") , iec_wind_type_std1e2_msg);
        const auto iec_turbc_std1e2_msg = R"(must be "A", "B", or number >= 0, for [TurbModel] == "IECKAI" and [IECstandard] == "1-ED2")";
        collector += validate_if(is_std1e2, met.iec_turb_c, VAR.ione_of({"A", "B"}) || VAR >= 0, iec_turbc_std1e2_msg);

        // Wind types supported by IEC 61400-1 Ed3 are the same as Ed4 (default), except that the A+ class is missing
        const auto is_std1e3_ntm = is_std1e3 && is_ntm;
        const auto iec_turbc_std1e3_ntm_msg = R"(must be "A", "B", "C", or number >= 0, for [TurbModel] == "IECKAI", [IECstandard] == "1-ED3", and [IEC_WindType] == "NTM")";
        collector += validate_if(is_std1e3_ntm, met.iec_turb_c, VAR.ione_of({"A", "B", "C"}) || VAR >= 0, iec_turbc_std1e3_ntm_msg);

        // Constraints on ETM wind type for IEC 61400-1 Ed3
        const auto is_std1e3_etm = is_std1e3 && when(met.iec_wind_type, classed_etm);
        const auto iec_turbc_std1e3_etm_msg = R"(must be "A", "B", or "C", for [TurbModel] == "IECKAI", [IECstandard] == "1-ED3", and [IEC_WindType] == "xETM")";
        collector += validate_if(is_std1e3_etm, met.iec_turb_c, VAR.ione_of({"A", "B", "C"}), iec_turbc_std1e3_etm_msg);
        collector += validate_if(is_std1e3_etm, met.etm_c, VAR > 0 || is_default, etmc_msg);

        // Mod: input for xEWMn will no longer be supported. A warning is currently issued.
        const auto classed_ewm_warning = R"(for this key, template "xEWMn" is not recommended. Please use "EWM" with a positive [URef] instead.)";
        collector += warn_if(is_std13 || is_std1e3, met.iec_wind_type, VAR.ione_of(classed_ewm), classed_ewm_warning);

        // Constraints on wind type for IEC 61400-2
        // todo: implement with reference to IEC 61400-2:2013, rather than the older version
        const auto iec_wind_type_std2_msg = R"(must be "NTM", for [TurbModel] == "IECKAI" and [IECstandard] == 2)";
        collector += validate_if(is_std2, met.iec_wind_type, VAR.ieq("NTM"), iec_wind_type_std2_msg);

        // In fact, IEC 61400-2:2013 does not have classes; it only has the unique I15. TurbSim uses "A" to mark this default class, and theoretically "DEFAULT" would be better.
        // However, for backward compatibility, it is left as is.
        const auto iec_turbc_std2_msg = R"(must be "A" or number >= 0, for [TurbModel] == "IECKAI" and [IECstandard] == 2)";
        collector += validate_if(is_std2, met.iec_turb_c, VAR.ieq("A") || VAR >= 0, iec_turbc_std2_msg);
    }

    static void validate_ieckai_uref(const Met &met, StatusAggregator& collector)
    {
        // Validate special URef
        // URef is ignored when the wind type input is xEWMn. The user should be warned.
        const auto is_classed_ewm = when(met.iec_wind_type, classed_ewm);
        const auto uref_ignored_msg = R"(this key is ignored and will be overwritten, for [IEC_WindType] == "xEWMn" since "xEWMn" uses fixed wind velocity)";
        collector += warn_if(is_classed_ewm, met.u_ref, uref_ignored_msg, Severity::coercion);

        // When the wind type is not a classed EWM, only positive numbers are allowed
        const auto is_not_classed_ewm = !is_classed_ewm;
        collector += validate_if(is_not_classed_ewm, met.u_ref, VAR > 0, pos_msg);
    }

    static void validate_ieckai_ref_ht(const Met &met, StatusAggregator& collector)
    {
        // Mod: add cases where ref_ht is not required
        const auto needs_ref_ht = !when(met.iec_wind_type, classed_ewm) && !when(met.wind_profile_type, "USR");
        collector += validate_if(needs_ref_ht, met.ref_ht, VAR > 0, pos_msg);
    }

    static void ieckai_warnings(const Met &met, StatusAggregator& collector)
    {
        // When NTM, issue a warning for iec_turbc == 0
        const auto is_ntm = when(met.iec_wind_type, "NTM");
        const auto iec_turbc_eq0_msg = "equals to 0. The generated wind field will be steady (no turbulence).";
        collector += warn_if(is_ntm, met.iec_turb_c, VAR == 0, iec_turbc_eq0_msg);

        // Mod: for non-NTM using the LOG wind profile, issue a warning instead of an error
        // todo: for xEWMn, explicitly state that it will be overwritten to PL
        const auto is_not_ntm = !is_ntm;
        const auto non_ntm_log_msg = R"(this value used with non-NTM wind type ([IEC_WindType] != "NTM") is not compliant with IEC standards. Use at your own risk.)";
        collector += warn_if(is_not_ntm, met.wind_profile_type, VAR.ieq("LOG"), non_ntm_log_msg);
    }


    void validate_ieckai(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;
        validate_ieckai_standard(met, collector);
        validate_ieckai_params(met, collector);
        validate_ieckai_uref(met, collector);
        validate_ieckai_ref_ht(met, collector);
        validate_profiles(met, collector);
        validate_z0_log_profile(met, collector);
        ieckai_warnings(met, collector);
        warn_rich_no_force_zero(non_iec_met, collector);
    }
}
