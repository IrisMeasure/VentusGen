//
// Declares the CUDA function for computing unit Fourier coefficient components
// from component coherence coefficients using a spectral grid and grid topology.
//

#ifndef VENTUSGEN_FOURIER_COEFFS_CUH
#define VENTUSGEN_FOURIER_COEFFS_CUH

#include "../../core/aliases.h"
#include "../../process/coherence/base.h"
#include "../../result/result.h"
#include "../../rng/rng.h"
#include "../../process/grid/spectral_grid.h"
#include "../../process/grid/grid_topology.h"
#include "../../resolver/specs.h"

namespace ventusgen::cuda {
    Result<MatrixXcr> cal_unit_fourier_coeffs_comp(const cpsd::CompCohCoeffs& comp_coh_coeffs,
                                                      const grid::SpectralGrid& spectral_grid,
                                                      const grid::GridTopology& grid,
                                                      RNG& rng,
                                                      const resolver::SolverSpec& solver_spec,
                                                      const resolver::RngSpec& rng_spec);
}

#endif // VENTUSGEN_FOURIER_COEFFS_CUH
