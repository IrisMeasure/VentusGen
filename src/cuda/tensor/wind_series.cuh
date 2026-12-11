//
// CUDA header for the wind series tensor synthesis.
// Declares build_wind_series_tensor, which computes a wind series
// tensor from a Mann tensor and tensor grid with a random strategy.

#ifndef VENTUSGEN_WIND_SERIES_CUH
#define VENTUSGEN_WIND_SERIES_CUH

#include "../../result/result.h"
#include "../../core/aliases.h"
#include "../../rng/rng.h"

#include "../../process/grid/tensor_grid.h"
#include "../../process/tensor/mann.h"

namespace ventusgen::cuda {
    Result<MatrixXr> build_wind_series_tensor(const tensor::MannTensor& tensor, const grid::TensorGrid& grid,
        std::variant<RNG* const, std::uint64_t> rnd_strategy, std::array<int, 3> order);
}


#endif // VENTUSGEN_WIND_SERIES_CUH
