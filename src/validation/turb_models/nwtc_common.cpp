//
// Common validation for NWTC turbulence model inputs.
// Provides validate_nwtc to check meteorological and non-IEC boundary conditions.


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {
    // smooth, wf_07d, wf_14d, wf_upw
    void validate_nwtc(const InputParameters& inputs, StatusAggregator& collector)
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
        validate_pc(non_iec_met, collector);
    }

}
