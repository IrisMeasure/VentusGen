//
// Validation for the Mann turbulence model. Provides validate_mann to check Mann parameters.

#ifndef VENTUSGEN_MANN_H
#define VENTUSGEN_MANN_H


#include "base.h"
#include "turb_models.h"

namespace ventusgen::validation::spec {

    void validate_mann(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &mann = inputs.mann_parameters;

        collector += validate(mann.ae, VAR > 0, pos_msg);
        collector += validate(mann.l_scale, VAR > 0, pos_msg);
        collector += validate(mann.gamma, VAR >= 0, non_neg_msg);
        collector += validate(mann.sinc_thres, VAR >= 0, non_neg_msg);
        collector += validate(mann.aperiodic_x, is_bool, bool_msg);
        collector += validate(mann.aperiodic_y, is_bool, bool_msg);
        collector += validate(mann.aperiodic_z, is_bool, bool_msg);

        validate_profiles(met, collector);
        validate_uref(met, collector);
        validate_ref_ht(met, collector);
        validate_z0_log_profile(met, collector);

        // todo: overwrite warnings

        collector += Status{Severity::warning,
            "[TurbModel] == \"MANN\"; the Mann model (an IEC 61400-1 turbulence model) is an "
            "EXPERIMENTAL feature in VentusGen: its implementation is ported from a reference "
            "implementation with modifications. Validate the generated field against your own "
            "reference before using it in production."};

        // [NoiseMode] selects the noise construction of the CPSD (spectral) path
        // only.  The Mann tensor path has its own sampler, so an explicit request
        // for exact complex-Gaussian noise cannot be honoured here.
        if (when(inputs.ventus_options.noise_mode, "ExactGaussian")) {
            collector += Status{Severity::info,
                "[NoiseMode] == \"ExactGaussian\" has no effect for [TurbModel] == \"MANN\"; "
                "the Mann tensor path draws its noise from its own sampler."};
        }
    }
}

#endif // VENTUSGEN_MANN_H
