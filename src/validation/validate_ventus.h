//
// Validation declarations for VentusGen options and expression inputs.
// Provides validate_ventus_options and, when USE_EXPR is enabled, validate_expr.

#ifndef VENTUSGEN_VALIDATION_VALIDATE_VENTUS_H
#define VENTUSGEN_VALIDATION_VALIDATE_VENTUS_H

#include "base.h"
#include "../io/input/input_parameters.h"

namespace ventusgen::ventus::validation {

#ifdef USE_EXPR
    void validate_expr(const bool is_uniform, const std::string& expr_str, StatusAggregator& collector);
#endif
    void validate_ventus_options(const VentusOptions& ventus_options, StatusAggregator& collector);
}

#endif // VENTUSGEN_VALIDATION_VALIDATE_VENTUS_H
