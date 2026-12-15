//
// Tensor dispatch header for turbulence tensor execution.
// Provides dispatch_tensor_execution to select and run a tensor model.

#ifndef VENTUSGEN_PROCESS_TENSOR_TENSOR_H
#define VENTUSGEN_PROCESS_TENSOR_TENSOR_H

#include "../../resolver/specs.h"
#include "mann.h"
#include "none.h"

namespace ventusgen::tensor {
    template <typename Executor>
    auto dispatch_tensor_execution(const resolver::ModelSpec& model_spec,
                                   const resolver::TensorSpec& tensor_spec,
                                   const grid::TensorGrid& tensor_grid, Executor&& exec)
    {
        switch (model_spec.turb_model) {
        case TurbModel::mann:
            return exec(make_mann_tensor(tensor_spec, tensor_grid));
        default:
            return exec(make_mann_tensor(tensor_spec, tensor_grid));
        }
    }
}

#endif // VENTUSGEN_PROCESS_TENSOR_TENSOR_H
