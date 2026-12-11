//
// Validation API for turb_models.
// This file provides validate_api, which checks meteorological boundary
// conditions and non-IEC meteorological boundary conditions.
//

#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {

    void validate_api(const InputParameters& inputs, StatusAggregator& collector)
    {
        // Mod: TurbSim rejects API + IECstandard == 3 ("only IECKAI valid for 61400-3"); VentusGen accepts.
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;
        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0_log_profile(met, collector);
        warn_rich_no_force_zero(non_iec_met, collector);
    }
}
