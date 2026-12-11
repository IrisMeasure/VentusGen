//
// Tensor dispatch header for turbulence tensor execution.
// Provides dispatch_tensor_execution to select and run a tensor model.

#ifndef VENTUSGEN_PROCESS_TENSOR_TENSOR_H
#define VENTUSGEN_PROCESS_TENSOR_TENSOR_H

#include "mann.h"
#include "none.h"

namespace ventusgen::tensor {
    template <typename Executor>
    auto dispatch_tensor_execution(const InputParameters& input_params, const grid::TensorGrid& tensor_grid, Executor&& exec)
    {
        switch (get_turb_model(input_params)) {
        case TurbModel::mann:
            return exec(make_mann_tensor(input_params, tensor_grid));
        default:
            return exec(make_mann_tensor(input_params, tensor_grid));
        }
    }
}

#endif // VENTUSGEN_PROCESS_TENSOR_TENSOR_H
