//
// Defines NoneTensor, a no-op tensor with zero operator(), matrix_l, and apply_filter.

#ifndef VENTUSGEN_PROCESS_TENSOR_NONE_H
#define VENTUSGEN_PROCESS_TENSOR_NONE_H


#include <Eigen/Dense>

#include "../core/aliases.h"

namespace ventusgen::tensor {
    struct NoneTensor
    {
        Matrix3r operator()(const real_t kx, const real_t ky, const real_t kz) const
        {
            return Matrix3r::Zero();
        }

        [[nodiscard]] Matrix3r matrix_l(const real_t kx, const real_t ky, const real_t kz) const
        {
            return Matrix3r::Zero();
        }

        [[nodiscard]] Vector3cr apply_filter(const real_t kx, const real_t ky, const real_t kz, const Vector3cr &rnd) const
        {
            return Vector3cr::Zero();
        }
    };
}

#endif // VENTUSGEN_PROCESS_TENSOR_NONE_H
