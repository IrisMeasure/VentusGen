//
// Time series generation for CPSD wind simulation.
// This header declares template helpers that build spectral fields,
// compute spectral amplitudes, apply spectra to Fourier coefficients,
// and synthesize wind time series from spectral and coherence models.

#ifndef VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_H
#define VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_H

#include <pocketfft_hdronly.h>

#include "../../core/aliases.h"
#include "../../core/concepts.h"
#include "../../core/constants.h"
#include "../../core/runtime_context.h"
#include "../../rng/rng.h"
#include "../coherence/coherence.h"
#include "../grid/spectral_grid.h"
#include "../grid/grid_topology.h"
#include "../grid/velocity_layout.h"
#include "../spectrum/spectrum.h"

#ifdef ENABLE_CUDA
#include "../../cuda/cpsd/fourier_coeffs.cuh"
#endif


namespace ventusgen::cpsd {
    template <HeightDependentSpectrumFunctor SpecFunctor>
    void make_spec_field(const SpecFunctor& spec, const real_t f, const grid::GridTopology& grid,
                         const grid::VelocityLayout& velocity_layout,
                         const int comp, VectorXr& spec_field)
    {
        // Based on the spatial grid and the precomputed wind profile, for regular grids, perform a 1d -> 2d transformation and write it into the vector.
        // Since the spectrum and wind profile depend only on height, for regular grids only one y profile needs to be computed and then broadcast.
        // Discrete points need to be handled separately.

        eigen_assert(spec_field.size() == grid.get_num_points(PointType::all)); // Assert that the input spectrum vector length equals the number of points
        eigen_assert(grid.get_num_z() == velocity_layout.get_velocity(PointType::regular).size());
        // Assert that the number of regular wind velocities equals the number of z-direction points in the regular grid
        VectorXr regular_spec(grid.get_num_z());
        spec(f, grid.get_reg_z_coord_slice(), velocity_layout.get_velocity(PointType::regular), comp, regular_spec); // Compute spectrum values along the z direction for regular grids

        // Broadcast the regular grid spectrum values. The procedure is as follows:
        // [sz0, sz1 ... sz_{nz-1}]^T                                  (Shape: nz x 1)
        //  -> {.transpose}
        //     [sz0, sz1 ... sz_{nz-1}]                                (Shape: 1 x nz)
        //  -> {.replicate}
        //             0   1  ...  nz-1
        //  0        [sz0 sz1 ... sz_{nz-1}
        //  1         sz0 sz1 ... sz_{nz-1}
        //                    ...
        //  ny-1      sz0 sz1 ... sz_{nz-1}]                           (Shape: ny x nz)
        //  -> {.reshaped}
        //     [sz0, sz0, ... sz_{nz-1}, sz_{nz-1}]^T                  (Shape: (ny x nz) x 1)
        spec_field.head(grid.get_num_points(PointType::regular))
            = regular_spec.transpose().replicate(velocity_layout.num_y, 1).reshaped();

        // Compute spectrum values for discrete irregular points
        const int64 n_dis = grid.get_num_points(PointType::discrete);
        VectorXr spec_dis(n_dis);
        spec(f, grid.get_dis_z_coords(), velocity_layout.get_velocity(PointType::discrete), comp, spec_dis);
        spec_field.tail(n_dis) = spec_dis;
    }

    template <UniformSpectrumFunctor SpecFunctor>
    real_t cal_spec_sqrt(const SpecFunctor &spec, const real_t f, const real_t half_delta_freq, const int comp)
    {
        return std::sqrt(half_delta_freq * std::abs(spec(f, comp)));
    }

    template <HeightDependentSpectrumFunctor SpecFunctor>
    void cal_spec_sqrt(const SpecFunctor &spec, const real_t f,
        const real_t half_delta_freq, const int comp, const grid::GridTopology &grid,
        const grid::VelocityLayout &velocity_layout, VectorXr& spec_val)
    {
        make_spec_field(spec, f, grid, velocity_layout, comp, spec_val);
        spec_val = (half_delta_freq * spec_val.cwiseMax(0.0_r)).cwiseSqrt();
    }

    template <SpectrumFunctor SpecFunctor>
    void add_spec_to_fourier_coeffs(const SpecFunctor &spec, const grid::SpectralGrid& spectral_grid, const grid::GridTopology &grid,
        const grid::VelocityLayout &velocity_layout, const int comp, MatrixXcr& fourier_coeffs)
    {
        const auto n_freqs = fourier_coeffs.cols();
        const auto n_points = fourier_coeffs.rows();
        const auto &freqs = spectral_grid.freqs;
        const auto half_delta_freq = 0.5_r * freqs(1);

        if constexpr (UniformSpectrumFunctor<SpecFunctor>) {
            // Skip the DC component
            for (int64 i_freq = 1; i_freq < n_freqs; ++i_freq) {
                fourier_coeffs.col(i_freq) *= cal_spec_sqrt(spec, freqs(i_freq), half_delta_freq, comp);
            }
        }
        else {
            VectorXr spec_val(n_points);
            for (int64 i_freq = 1; i_freq < n_freqs; ++i_freq) {
                make_spec_field(spec, freqs(i_freq), grid, velocity_layout, comp, spec_val);
                spec_val = (half_delta_freq * spec_val.cwiseMax(0.0_r)).cwiseSqrt();
                fourier_coeffs.col(i_freq) = fourier_coeffs.col(i_freq).cwiseProduct(spec_val);
            }
        }
    }

    template <SpectrumFunctor SpecFunctor>
    Result<MatrixXr> cal_wind_series(const SpecFunctor& spec,
                                     const CohCoeffs& coh_coeffs,
                                     const grid::SpectralGrid& spectral_grid,
                                     const grid::GridTopology& grid,
                                     const grid::VelocityLayout& velocity_layout,
                                     RNG& rng,
                                     const RuntimeContext run_ctx)
    {
        const int64 n_points = grid.get_num_points(PointType::all);
        const int64 n_freqs = spectral_grid.freqs.size();
        const int64 n_times = 2 * (n_freqs - 1);

        //  vel_ts (shape = nt x (3 * np)) =
        //             p0u, p1u, p2u, ...  p0v, p1v, p2v, ... p0w, p1w, p2w, ...
        //  t0
        //  t1
        //  t2                         Velocities
        //  ...
        //  t_{nt-1}
        MatrixXr vel_ts(n_times, wind_comps * n_points);

        // For steady wind, we don't need to enter the frequency domain
        if constexpr (std::is_same_v<SpecFunctor, IeckaiSpectrum> || std::is_same_v<SpecFunctor, IecvkmSpectrum>) {
            if (spec.sigma[u_comp] == 0.0_r) {
                vel_ts.setZero();
                return Result<MatrixXr>::success(std::move(vel_ts));
            }
        } else if constexpr (std::is_same_v<SpecFunctor, NoneSpectrum>) {
            vel_ts.setZero();
            return Result<MatrixXr>::success(std::move(vel_ts));
        }

        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            const auto comp_coh_coeffs = CompCohCoeffs(coh_coeffs, i_comp);

            // fourier_coeffs_res ~ Result<MatrixXcr, *> in Rust with project specialization
            // target can be obtained by .unwrap()
            // fourier_coeffs (shape = np x nf) =
            //             f0, f1, ... f_{nf-1}
            //  p0
            //  p1
            //  p2         Fourier coeffs (complex value)
            //  ...
            //  p_{np-1}
#ifdef ENABLE_CUDA
            auto fourier_coeffs_res = cuda::cal_unit_fourier_coeffs_comp(comp_coh_coeffs, spectral_grid, grid, rng, run_ctx);
#else
            auto fourier_coeffs_res = cal_unit_fourier_coeffs_comp(comp_coh_coeffs, spectral_grid, grid, rng, run_ctx);
#endif
            if (!fourier_coeffs_res) { return Result<MatrixXr>::error(fourier_coeffs_res.message()); }

            auto fourier_coeffs = std::move(fourier_coeffs_res).unwrap();
            add_spec_to_fourier_coeffs(spec, spectral_grid, grid, velocity_layout, i_comp, fourier_coeffs);
            const int64 offset = i_comp * n_times * n_points;

            // Since Eigen objects are column major, the memory layout of Fourier coefficients is:
            // p0f0, p1f0, ... p_{np-1}f0, ..., p0f_{nf-1}, p1f_{nf-1}, ... p_{np-1}f_{nf-1}
            //              ||                                      ||
            //         number = n_p        ...                  number = n_p
            //                        total = nf * np
            //
            // Then, the input stride for axis 0 is n_points * sizeof(complex_t),
            //                        for axis 1 is sizeof(complex_t),
            // and the backward fft will be performed on axis 0,
            // which means a point-wise transformation:
            // [   p0f0,      p0f1,      ...,        p0f_{nf-}   ]  <- perform on this
            // [   p1f0,      p1f1,      ...,        p1f_{nf-}   ]  <- on this
            //                           ...
            // [p_{np-1}f0, p_{np-1}f1,  ...,     p_{np-1}f_{nf-}]  <- and finally on this
            //
            // The output stride for axis 0 is sizeof(real_t),
            //                   for axis 1 is n_times * sizeof(real_t),
            // which means the order of writing to memory is:
            //
            // [    p0t0,      p0t1,    ...,    p0t_{nt-1}    ]^T <- col0
            // [    p1t0,      p1t1,    ...,    p1t_{nt-1}    ]^T <- col1
            //                          ...
            // [ p_{np-1}t0, p{np-1}t1, ..., p_{np-1}t_{nt-1} ]^T <- col_{np-1}
            //
            // It equals to:
            // vel_ts block (for u, v, w comps, shape = n_times x n_points)
            //             p0, p1, p2, ... p_{np-1}
            //  t0
            //  t1
            //  t2             Velocities
            //  ...
            //  t_{nt-1}
            const pocketfft::shape_t shape = {static_cast<size_t>(n_times), static_cast<size_t>(n_points)};
            const pocketfft::stride_t stride_in = {
                static_cast<ptrdiff_t>(n_points * sizeof(complex_t)),
                static_cast<ptrdiff_t>(sizeof(complex_t))
            };
            const pocketfft::stride_t stride_out = {
                static_cast<ptrdiff_t>(sizeof(real_t)),
                static_cast<ptrdiff_t>(n_times * sizeof(real_t))
            };
            pocketfft::c2r(shape, stride_in, stride_out, 0, pocketfft::BACKWARD,
                           fourier_coeffs.data(), vel_ts.data() + offset, 1.0_r);
        }

        return Result<MatrixXr>::success(std::move(vel_ts));
    }
}

#endif // VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_H
