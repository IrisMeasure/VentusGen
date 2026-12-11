//
// Validation for the none turbulence model.
// Provides validate_none, which checks meteorological boundary condition inputs.

#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {

    void validate_none(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;

        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0_log_profile(met, collector);
    }
}
