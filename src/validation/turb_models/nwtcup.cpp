//
// Validation helpers for the NWTCUP turbulence model.
// Provides validate_nwtcup to check meteorological and non-IEC boundary conditions.


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {
    static void warn_rich_no_force_unit(const NonIecMet& non_iec_met, StatusAggregator& collector)
    {
        constexpr std::string_view force_range_richno_msg = R"(Value will be ignored and overwritten with {}, for [TurbModel] == "NWTCUP". )"
                                        "It is NOT recommended to rely on this implicit behavior.)";
        const auto force_richno_over_1_msg = fmt::format(force_range_richno_msg, 1);
        const auto force_richno_below_neg1_msg = fmt::format(force_range_richno_msg, -1);
        collector += warn(non_iec_met.rich_no, VAR > 1, force_richno_over_1_msg, Severity::coercion);
        collector += warn(non_iec_met.rich_no, VAR < -1, force_richno_below_neg1_msg, Severity::coercion);
    }

    void validate_nwtcup(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0(met, collector);
        validate_latitude(non_iec_met, collector);
        validate_ustar(non_iec_met, collector);
        validate_zi(non_iec_met, collector);
        warn_rich_no_force_unit(non_iec_met, collector);
        validate_pc(non_iec_met, collector);
    }
}
