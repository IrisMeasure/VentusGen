//
// Provides get_srm_method to select the SRM method based on the turbulence model.

#ifndef VENTUSGEN_PROCESS_SRM_METHOD_H
#define VENTUSGEN_PROCESS_SRM_METHOD_H

#include "../core/enums.h"
#include "../io/input/input_parameters.h"
#include "common.h"

namespace ventusgen {
    inline Method get_srm_method(const InputParameters& inputs)
    {
        if (get_turb_model(inputs) == TurbModel::mann) {
            return Method::tensor;
        }
        return Method::cpsd;
    }
}

#endif // VENTUSGEN_PROCESS_SRM_METHOD_H
