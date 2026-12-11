//
// Validation for user-specified turbulence model inputs; provides validate_user_spec and validate_usrinp_path.


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {
    static void validate_usrinp_path(const Met &met, StatusAggregator& collector)
    {
        // For the path and related CSV data, validation is deferred until after reading; here only check that the path is a non-empty string.
#ifdef USE_EXPR
        collector += validate(met.user_file, is_string && VAR != "", R"(must be a non-empty string, for [TurbModel] == "USRINP", "UEXPR" or "HDEXPR")");
#else
        collector += validate(met.user_file, is_string && VAR != "", R"(must be a non-empty string, for [TurbModel] == "USRINP".)"
            "\nTo enable expression support (the \"UEXPR\" and \"HDEXPR\" options), set the build flag -DENABLE_EXPR=ON.");
#endif
    }

    void validate_user_spec(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;

        validate_usrinp_path(met, collector);

#ifdef USE_EXPR
        if (when(met.turb_model, {"UEXPR", "HDEXPR"})) {
            collector += Status{Severity::warning,
                "[TurbModel] == \"UEXPR\"/\"HDEXPR\"; user-defined expressions are an EXPERIMENTAL feature in "
                "VentusGen: the expression support is currently minimal, so please verify the generated "
                "turbulence field yourself."};
        }
#endif
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_profiles(met, collector);
        validate_z0_log_profile(met, collector);
    }
}
