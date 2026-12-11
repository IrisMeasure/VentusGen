//
// Declares the validation interface for user data.
// Provides validate_user_data to validate user data against input parameters.

#ifndef VENTUSGEN_VALIDATION_USER_DATA_H
#define VENTUSGEN_VALIDATION_USER_DATA_H

#include "base.h"
#include "../dataframe/dataframe.h"
#include "../io/input/input_parameters.h"

namespace ventusgen::validation {
    StatusAggregator validate_user_data(const InputParameters &inputs, const UserData &user_data);
}

#endif // VENTUSGEN_VALIDATION_USER_DATA_H
