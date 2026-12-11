//
// Header for turbulence model validation functions in ventusgen::validation::spec (validate_api, validate_ieckai, validate_iecvkm, validate_none, validate_nwtc, validate_nwtcup, validate_user_spec, validate_mann).

#ifndef VENTUSGEN_VALIDATION_TURB_MODELS_TURB_MODELS_H
#define VENTUSGEN_VALIDATION_TURB_MODELS_TURB_MODELS_H

namespace ventusgen::validation::spec {
    void validate_api(const InputParameters& inputs, StatusAggregator& collector);
    void validate_ieckai(const InputParameters& inputs, StatusAggregator& collector);
    void validate_iecvkm(const InputParameters& inputs, StatusAggregator& collector);
    void validate_none(const InputParameters& inputs, StatusAggregator& collector);
    void validate_nwtc(const InputParameters& inputs, StatusAggregator& collector);
    void validate_nwtcup(const InputParameters& inputs, StatusAggregator& collector);
    void validate_user_spec(const InputParameters& inputs, StatusAggregator& collector);
    void validate_mann(const InputParameters& inputs, StatusAggregator& collector);
}

#endif // VENTUSGEN_VALIDATION_TURB_MODELS_TURB_MODELS_H
