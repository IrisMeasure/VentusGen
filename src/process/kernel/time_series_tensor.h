//
// Defines time-series tensor generation for wind fields. Provides build_wind_series_tensor, get_real_wind_series_tensor and cal_wind_series_tensor.

#ifndef VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_TENSOR_H
#define VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_TENSOR_H

#include <pocketfft_hdronly.h>

#include "../../core/aliases.h"
#include "../../core/concepts.h"
#include "../../core/constants.h"
#include "../../core/utils.h"
#include "../../resolver/specs.h"
#include "../../rng/rng.h"
#include "../../rng/complex_gaussian_generator.h"

#include "../grid/tensor_grid.h"


#ifdef ENABLE_CUDA
#include "../cuda/tensor/wind_series.cuh"
#endif

namespace ventusgen::tensor {
    template <SpectralTensorFunctor TensorFunctor>
    Result<MatrixXr> build_wind_series_tensor(const TensorFunctor& tensor,
                                                  const grid::TensorGrid& grid, RNG& rng, const unsigned int n_threads)
    {
        const auto& kxs = grid.kxs;
        const auto& kys = grid.kys;
        const auto& kzs = grid.kzs;

        const int64 n_kxs = kxs.size();
        const int64 n_kys = kys.size();
        const int64 n_kzs = kzs.size();
        const auto n_wave_numbers = n_kxs * n_kys * n_kzs;

        const auto nx = grid.nx;
        const auto ny = grid.ny;
        const auto nz = grid.nz;
        const auto n_spatial_points = nx * ny * nz;
        MatrixX3cr fourier_coeffs(n_wave_numbers, wind_comps);

        const auto actual_threads = utils::get_actual_threads(n_threads, n_wave_numbers);
        const bool multi_threaded = actual_threads > 1;
        // UnitGaussianGenerator cg_generator{rng, n_wave_numbers, wind_comps, multi_threaded};

        std::vector<std::jthread> threads;
        threads.reserve(actual_threads);
        std::atomic<int64_t> next_block_start{0}; // global work counter
        constexpr int64_t block_size = 64; // task granularity (smaller gives better load balance but higher atomic overhead)

        VectorXr re(wind_comps * n_wave_numbers);
        VectorXr im(wind_comps * n_wave_numbers);
        Ziggurat zig(rng);
        const auto re_span = std::span{re.data(), static_cast<size_t>(re.size())};
        const auto im_span = std::span{im.data(), static_cast<size_t>(im.size())};
        zig.fill(re_span);
        zig.fill(im_span);
        re *= runtime::inv_sqrt2;
        im *= runtime::inv_sqrt2;

        auto worker = [&] {
            while (true) {
                const int64_t start_i = next_block_start.fetch_add(block_size, std::memory_order_relaxed);
                if (start_i >= n_wave_numbers) { break; }
                const int64_t end_i = std::min(start_i + block_size, n_wave_numbers);

                // ------------------------------------------------------------------
                // Fold planes (kz = 0 and the z-Nyquist plane): each of them is its
                // own conjugate under kz -> -kz, so a real field requires the (kx, ky)
                // spectrum on that plane to be 2D-Hermitian,
                //   X(-kx, -ky, kz) = conj(X(kx, ky, kz)).
                // This is not optional for the C2R stage: pocketfft tolerates a
                // non-Hermitian slice and silently drops the imaginary part of the kz
                // boundary (which would lose half of that plane's energy), while cuFFT
                // documents non-Hermitian C2R input as undefined behaviour. Dividing
                // the energy by two would restore the variance but not the per-mode
                // structure, and cuFFT would still receive an invalid slice, so the
                // fold is done explicitly here exactly as in the CUDA kernel
                // (is_fold / is_rep), which is what keeps the CPU and CUDA
                // fields identical. Self-conjugate points ((0,0), the x/y-Nyquist
                // points and their combinations) use real noise scaled by sqrt(2),
                // compensating the discarded imaginary degree of freedom.
                // ------------------------------------------------------------------
                for (int64_t i = start_i; i < end_i; ++i) {
                    const int64 i_kx = i / (n_kys * n_kzs);
                    const int64 i_ky = (i / n_kzs) % n_kys;
                    const int64 i_kz = i % n_kzs;

                    // Decision variables share names and structure with the GPU kernel: is_fold / pkx,pky / self_c / is_rep
                    const bool is_fold = (i_kz == 0) || (nz == 2 * i_kz);
                    int64 pkx = i_kx, pky = i_ky;
                    bool self_c = false, is_rep = true;
                    if (is_fold) {
                        pkx = (i_kx == 0) ? 0 : n_kxs - i_kx;
                        pky = (i_ky == 0) ? 0 : n_kys - i_ky;
                        self_c = (pkx == i_kx) && (pky == i_ky);
                        is_rep = self_c || i_kx < pkx || (i_kx == pkx && i_ky < pky);
                    }
                    if (!is_rep) continue; // Non-representative point: this row is double-written by the representative point's owner

                    // Noise: constructed once; self-conjugate points use sqrt(2)*Re, real-in/real-out automatically satisfies a real spectrum
                    Vector3cr rnd{
                        complex_t{re(wind_comps * i + u_comp), im(wind_comps * i + u_comp)},
                        complex_t{re(wind_comps * i + v_comp), im(wind_comps * i + v_comp)},
                        complex_t{re(wind_comps * i + w_comp), im(wind_comps * i + w_comp)},
                    };
                    if (self_c) {
                        for (int c = 0; c < wind_comps; ++c) {
                            rnd(c) = complex_t{runtime::sqrt2 * rnd(c).real(), 0.0_r};
                        }
                    }

                    // rep is itself: evaluate once at its own k (isomorphic to the GPU evaluating at r_k)
                    const Vector3cr v = tensor.apply_filter(kxs[i_kx], kys[i_ky], kzs[i_kz], rnd);
                    fourier_coeffs.row(i) = v.transpose();
                    if (is_fold && !self_c) {
                        const int64 j = (pkx * n_kys + pky) * n_kzs + i_kz;
                        fourier_coeffs.row(j) = v.conjugate().transpose();
                    }
                }
            }
        };

        // Launch threads
        for (unsigned int i = 0; i < actual_threads; ++i) { threads.emplace_back(worker); }
        for (auto& t : threads) { if (t.joinable()) { t.join(); } }
        MatrixXr vel_ts_full(nx, wind_comps * ny * nz);

        constexpr auto two_pi_cb = runtime::two_pi * runtime::two_pi * runtime::two_pi;
        const real_t fft_scale = std::sqrt(two_pi_cb / (grid.lx * grid.ly * grid.lz));

        const pocketfft::shape_t shape = {static_cast<size_t>(nx), static_cast<size_t>(ny), static_cast<size_t>(nz)};
        const pocketfft::stride_t stride_in = {
            static_cast<ptrdiff_t>(n_kys * n_kzs * sizeof(complex_t)),
            static_cast<ptrdiff_t>(n_kzs * sizeof(complex_t)),
            static_cast<ptrdiff_t>(sizeof(complex_t))
        };

        const pocketfft::stride_t stride_out = {
            static_cast<ptrdiff_t>(sizeof(real_t)),
            static_cast<ptrdiff_t>(nx * sizeof(real_t)),
            static_cast<ptrdiff_t>(nx * ny * sizeof(real_t))
        };

        for (int i_comp = u_comp; i_comp != wind_comps; ++i_comp) {
            pocketfft::c2r(shape, stride_in, stride_out, {0, 1, 2}, pocketfft::BACKWARD,
                           fourier_coeffs.data() + i_comp * fourier_coeffs.rows(),
                           vel_ts_full.data() + i_comp * n_spatial_points, fft_scale, actual_threads);
        }
        return Result<MatrixXr>::success(std::move(vel_ts_full));
    }

    inline MatrixXr get_real_wind_series_tensor(const MatrixXr& vel_ts_full, const grid::TensorGrid& grid)
    {
        const auto nx_eff = grid.n_out_times;
        const auto ny_eff = grid.aperiodic_y ? grid.ny / 2 : grid.ny;
        const auto nz_eff = grid.aperiodic_z ? grid.nz / 2 : grid.nz;

        if (nx_eff == grid.nx && ny_eff == grid.ny && nz_eff == grid.nz) { return vel_ts_full; }

        MatrixXr vel_ts(nx_eff, wind_comps * ny_eff * nz_eff);
        for (int64 i_comp = 0; i_comp < wind_comps; ++i_comp) {
            for (int64 iz = 0; iz < nz_eff; ++iz) {
                const int64 src_start_col = i_comp * (grid.ny * grid.nz) + iz * grid.ny;
                const int64 dst_start_col = i_comp * (ny_eff * nz_eff) + iz * ny_eff;
                vel_ts.block(0, dst_start_col, nx_eff, ny_eff) =
                    vel_ts_full.block(0, src_start_col, nx_eff, ny_eff);
            }
        }
        return vel_ts;
    }

    template <SpectralTensorFunctor TensorFunctor>
    Result<MatrixXr> cal_wind_series_tensor(const TensorFunctor& tensor,
                                            const grid::TensorGrid& grid, RNG& rng,
                                            const resolver::SolverSpec& solver_spec)
    {
#ifdef ENABLE_CUDA
        // Philox has no host state: hand the seed to the cuRAND kernel instead of
        // the CPU-generated-noise path.
        const std::variant<RNG* const, std::uint64_t> rnd_strategy =
            rng.device_only() ? std::variant<RNG* const, std::uint64_t>{rng.seed}
                              : std::variant<RNG* const, std::uint64_t>{&rng};
        auto vel_ts_full_res = cuda::build_wind_series_tensor(tensor, grid, rnd_strategy, {2, 1, 0});
#else
        auto vel_ts_full_res = build_wind_series_tensor(tensor, grid, rng, solver_spec.parallelism);
#endif
        if (!vel_ts_full_res) { return Result<MatrixXr>::error(vel_ts_full_res.message()); }
        return Result<MatrixXr>::success(get_real_wind_series_tensor(std::move(vel_ts_full_res).unwrap(), grid));
    }
}

#endif // VENTUSGEN_PROCESS_KERNEL_TIME_SERIES_TENSOR_H
