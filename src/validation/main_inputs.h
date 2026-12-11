//
// Declares main input validation, exposing validate_main_inputs for InputParameters.


#ifndef VENTUSGEN_VALIDATION_MAIN_INPUTS_H
#define VENTUSGEN_VALIDATION_MAIN_INPUTS_H

#include "../io/input/input_parameters.h"
#include "base.h"

namespace ventusgen::validation
{
    StatusAggregator validate_main_inputs(const InputParameters& inputs);
}

#endif // VENTUSGEN_VALIDATION_MAIN_INPUTS_H
