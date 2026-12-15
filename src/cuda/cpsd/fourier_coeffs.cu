//
// CUDA implementation for computing unit Fourier coefficients; provides build_coherence_kernel_unified, build_api_coherence_kernel, veers_scaling_kernel, and cal_unit_fourier_coeffs_comp.

#include "fourier_coeffs.cuh"

#include <curand_kernel.h>
#include <curand_normal.h>
#include <cusolverDn.h>

#include "../utils.cuh"
#include "../math_utils.cuh"

#include "../../result/result.h"
#include "../../resolver/specs.h"
#include "../../process/coherence/base.h"
#include "../../process/coherence/degeneracy_checker.h"
#include "../../process/grid/spectral_grid.h"
#include "../../process/grid/grid_topology.h"
#include "../../rng/rng.h"
#include "../../rng/complex_gaussian_generator.h"


namespace ventusgen::cuda {


    template <bool IsGeneral>
    __global__ void build_coherence_kernel_unified(
        const real_t f,
        const int n_points,
        const real_t* __restrict__ d_points,
        const real_t decrement,
        const real_t offset,
        const real_t inv_u_hub,
        const real_t coh_exp, // used only when IsGeneral=true
        real_t* __restrict__ d_coh
    )
    {
        const int i = blockIdx.x * blockDim.x + threadIdx.x;
        const int j = blockIdx.y * blockDim.y + threadIdx.y;
        // 1. Extract common logic (note: previously discussed, better to move this line to CPU-side precomputation and pass it in)
        const real_t term1 = f * inv_u_hub;
        const real_t term2 = offset;
        const real_t sqrt_val = sqrt(term1 * term1 + term2 * term2);

        if (i < n_points && j < n_points) {
            const size_t col_major_idx = static_cast<size_t>(j) * n_points + i;
            const real_t* ptr_y = d_points;
            const real_t* ptr_z = d_points + n_points;
            // Common logic: compute physical distance on the fly
            const real_t dy = ptr_y[i] - ptr_y[j];
            const real_t dz = ptr_z[i] - ptr_z[j];
            const real_t d = sqrt(dy * dy + dz * dz);
            // 2. DRY core: compile-time branch, no runtime if performance loss
            real_t final_exponent = -d * decrement * sqrt_val;
            if constexpr (IsGeneral) {
                const real_t zm = 0.5_r * (ptr_z[i] + ptr_z[j]);
                const real_t general_model_term = pow(d / zm, coh_exp);
                final_exponent *= general_model_term;
            }
            d_coh[col_major_idx] = exp(final_exponent);
        }
    }

    __global__ void build_api_coherence_kernel(
        const real_t f,
        const int n_points,
        const real_t* __restrict__ d_points,
        const real_t inv_u10,
        real_t* __restrict__ d_coh
    )
    {
        // x dimension corresponds to row i, ensuring contiguous threads access contiguous memory (memory coalescing)
        const int i = blockIdx.x * blockDim.x + threadIdx.x;
        // y dimension corresponds to column j
        const int j = blockIdx.y * blockDim.y + threadIdx.y;

        constexpr real_t qk[grid_dim]{1.00_r, 1.25_r};
        constexpr real_t pk[grid_dim]{0.4_r, 0.5_r};
        constexpr real_t rk[grid_dim]{0.92_r, 0.85_r};
        constexpr real_t ak[grid_dim]{45.0_r, 13.0_r};

        const real_t f_pow_rk[grid_dim] = {pow(f, rk[y_coord]), pow(f, rk[z_coord])};

        if (i < n_points && j < n_points) {
            // Column-major 1D index required by cuSOLVER: index = j * n_points + i
            const size_t col_major_idx = static_cast<size_t>(j) * n_points + i;

            // Get coordinate pointers in SoA layout
            const real_t* ptr_y = d_points;
            const real_t* ptr_z = d_points + n_points;

            // Compute physical distance on the fly
            const real_t zi = ptr_z[i];
            const real_t zj = ptr_z[j];
            const real_t dy = ptr_y[i] - ptr_y[j];
            const real_t dz = ptr_z[i] - ptr_z[j];
            // API coherence, matching TSsubs.f90 CalcFourierCoeffs_API and the
            // CPU builder (build_api_coh_matrix): the y and z terms use their
            // own separation, not the Euclidean distance, and each term uses
            // its own vertical exponent Pc (0.4 for u, 0.5 for w; the kernel
            // table stores Pc, hence the extra 0.5 factor on the exponent).
            //   A_Y = Alpha_u * f^Rc_u * |dy|^Qc_u * (zi*zj/H^2)^(-Pc_u/2)
            //   A_Z = Alpha_w * f^Rc_w * |dz|^Qc_w * (zi*zj/H^2)^(-Pc_w/2)
            const real_t abs_dy = fabs(dy);
            const real_t abs_dz = fabs(dz);
            const real_t pow_term = zi * zj / 100.0_r;

            const real_t Ay = ak[y_coord] * f_pow_rk[y_coord] * pow(abs_dy, qk[y_coord]) *
                              pow(pow_term, -pk[y_coord] * 0.5_r);
            const real_t Az = ak[z_coord] * f_pow_rk[z_coord] * pow(abs_dz, qk[z_coord]) *
                              pow(pow_term, -pk[z_coord] * 0.5_r);
            d_coh[col_major_idx] = exp(-inv_u10 * sqrt(Ay * Ay + Az * Az));
        }
    }
    __global__ void veers_scaling_kernel(
         const int n_points,
         const real_t* __restrict__ d_L, // lower triangular Cholesky matrix (column-major)
         const real_t* __restrict__ d_noise, // phase array for the current frequency
         real2* __restrict__ d_out // output complex Fourier coefficients
     )
    {
        const int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n_points) {
            real_t sum_real = 0.0f;
            real_t sum_imag = 0.0f;
            for (int j = 0; j <= i; ++j) {
                // Read L matrix in column-major order; contiguous threads within a warp access contiguous memory
                const real_t L_ij = d_L[j * n_points + i];
                const real_t re = d_noise[j * 2]; // contiguous read
                const real_t im = d_noise[j * 2 + 1];

                sum_real += L_ij * re;
                sum_imag += L_ij * im;
            }
            d_out[i] = make_real2(sum_real, sum_imag);
        }
    }


    // Philox fill for the cpsd path: one thread per (frequency, point) complex value.
    // Frequencies 1 .. n_freqs-2 are written; DC (0) and Nyquist (n_freqs-1) are left
    // untouched and zeroed by the caller.  The wind component enters the Philox
    // counter because the host path advances a single RNG stream across the three
    // component calls, so u/v/w must not share noise.
    __global__ void fill_complex_noise_philox(
        real2* __restrict__ d_noise,
        const int64 n_points,
        const int64 n_freqs,
        const int64 first_block, // block index of frequency 1 in d_noise
        const int wind_comp,
        const bool exact_gaussian,
        const std::uint64_t seed)
    {
        const int64 idx = static_cast<int64>(blockIdx.x) * static_cast<int64>(blockDim.x) + static_cast<int64>(threadIdx.x);
        const int64 n_used = (n_freqs - 2) * n_points;
        if (idx >= n_used) return;

        const int64 i_freq = 1 + idx / n_points;
        const int64 i_point = idx % n_points;

        const auto counter = (static_cast<std::uint64_t>(wind_comp) * static_cast<std::uint64_t>(n_freqs) +
                              static_cast<std::uint64_t>(i_freq)) *
                                 static_cast<std::uint64_t>(n_points) +
                             static_cast<std::uint64_t>(i_point);
        curandStatePhilox4_32_10_t state;
        curand_init(seed, counter, 0, &state);

        real_t re = 0.0_r;
        real_t im = 0.0_r;
        if (exact_gaussian) {
            // Same contract as the host Ziggurat path: each part is N(0, 1/2).
#ifdef USE_DOUBLE
            const auto normal = curand_normal2_double(&state);
#else
            const auto normal = curand_normal2(&state);
#endif
            re = static_cast<real_t>(normal.x) * runtime::inv_sqrt2;
            im = static_cast<real_t>(normal.y) * runtime::inv_sqrt2;
        } else {
            // Asymptotic ("compat") mode: unit-amplitude complex phase from a uniform
            // angle, exactly like the non-exact host generator.
#ifdef USE_DOUBLE
            const auto uniform = curand_uniform_double(&state);
#else
            const auto uniform = static_cast<real_t>(curand_uniform(&state));
#endif
            const auto angle = uniform * runtime::two_pi;
            re = cos(angle);
            im = sin(angle);
        }
        d_noise[(first_block + i_freq - 1) * n_points + i_point] = make_real2(re, im);
    }

    // Device noise block shared by both branches of cal_unit_fourier_coeffs_comp.
    //
    // Layout: block (first_block + i_freq - 1) holds the n_points complex values of
    // frequency i_freq, point j at element j of the block -- identical to what the
    // host path copies into d_rnd.  With first_block = 0 this is the d_rnd layout
    // read by veers_scaling_kernel; with first_block = 1 it is the plain
    // (n_freqs x n_points) column-major layout of the "no coherence" branch.  Both
    // ts_compat settings map onto it: CompatGaussianGenerator fills point-major and
    // is transposed by the host path, UnitGaussianGenerator is freq-major already.
    static Status fill_philox_noise(real2* d_noise, const int64 n_points, const int64 n_freqs, const int64 first_block,
                                    const int wind_comp, const bool exact_gaussian, const std::uint64_t seed)
    {
        const int64 n_values = (n_freqs - 2) * n_points;
        if (n_values <= 0) { return {}; }
        constexpr int64 threads_per_block = 256;
        const int64 blocks = 1 + (n_values - 1) / threads_per_block;
        fill_complex_noise_philox<<<static_cast<unsigned int>(blocks), static_cast<unsigned int>(threads_per_block)>>>(
            d_noise, n_points, n_freqs, first_block, wind_comp, exact_gaussian, seed);
        if (const cudaError_t err = cudaPeekAtLastError(); err != cudaSuccess) {
            return {Severity::fatal, fmt::format("fill_complex_noise_philox launch failed: {}", cudaGetErrorString(err))};
        }
        // The per-stream kernels that consume the buffer must see the completed fill.
        if (const cudaError_t err = cudaDeviceSynchronize(); err != cudaSuccess) {
            return {Severity::fatal, fmt::format("fill_complex_noise_philox execution failed: {}", cudaGetErrorString(err))};
        }
        return {};
    }


    __host__ Result<MatrixXcr> cal_unit_fourier_coeffs_comp(const cpsd::CompCohCoeffs& comp_coh_coeffs,
                                                            const grid::SpectralGrid& spectral_grid,
                                                            const grid::GridTopology& grid,
                                                            RNG& rng,
                                                            const resolver::SolverSpec& solver_spec,
                                                            const resolver::RngSpec& rng_spec)
    {
        const auto n_freqs = spectral_grid.freqs.size();
        const auto n_points = grid.get_num_points(PointType::all);
        const auto& freqs = spectral_grid.freqs;
        const int64 nyquist_idx = n_freqs - 1;
        const auto inv_u_hub = 1.0_r / comp_coh_coeffs.u_hub;
        const auto inv_u10 = 1.0_r / comp_coh_coeffs.u10;

        MatrixXcr fourier_coeffs(n_points, n_freqs);
        // Effective noise distribution of the host path: CompatGaussianGenerator
        // (ts_compat) always uses uniform phases, UnitGaussianGenerator produces exact
        // Gaussians only when ExactGaussian is on.
        const bool exact_gaussian = rng_spec.exact_gaussian && !rng_spec.ts_compat;
        if (comp_coh_coeffs.coh_type == CohModel::none || check_degeneracy(freqs(1), comp_coh_coeffs, grid)) {
            if (rng.device_only()) {
                auto d_noise_res = DeviceBuffer<real2>::alloc(n_points * n_freqs);
                if (!d_noise_res) { return Result<MatrixXcr>::error(d_noise_res.message()); }
                const auto d_noise = std::move(d_noise_res).unwrap();
                if (const auto status = fill_philox_noise(d_noise.get(), n_points, n_freqs, 1, comp_coh_coeffs.wind_comp,
                                                          exact_gaussian, rng.seed);
                    !status) {
                    return Result<MatrixXcr>::error(status.message());
                }
                if (const cudaError_t err = cudaMemcpy(fourier_coeffs.data(), d_noise.get(), n_points * n_freqs * sizeof(real2),
                                                       cudaMemcpyDeviceToHost);
                    err != cudaSuccess) {
                    return Result<MatrixXcr>::error(fmt::format("cudaMemcpy of the Philox noise failed: {} : {}",
                                                                cudaGetErrorName(err), cudaGetErrorString(err)));
                }
                fourier_coeffs.col(dc_idx).setZero();
                fourier_coeffs.col(nyquist_idx).setZero();
                return Result<MatrixXcr>::success(std::move(fourier_coeffs));
            }
            constexpr bool multi_threaded = false;
            auto cg_generator = ComplexGaussianGenerator(rng, n_freqs - 1, n_points, rng_spec.ts_compat, rng_spec.exact_gaussian, multi_threaded);
            for (int64 idx_freq = 1; idx_freq < nyquist_idx; ++idx_freq) {
                cg_generator.fill({fourier_coeffs.col(idx_freq).data(), static_cast<size_t>(fourier_coeffs.col(idx_freq).rows())}, idx_freq - 1);
            }
            fourier_coeffs.col(dc_idx).setZero();
            fourier_coeffs.col(nyquist_idx).setZero();
            return Result<MatrixXcr>::success(std::move(fourier_coeffs));
        }

        const MatrixX2r transposed_points = grid.get_points().transpose();
        auto d_points_res = make_device_buffer(std::span{transposed_points.data(), static_cast<size_t>(transposed_points.size())});
        if (!d_points_res) { return Result<MatrixXcr>::error(d_points_res.message()); }
        const auto d_points = std::move(d_points_res).unwrap();

        DeviceBuffer<real_t> d_rnd;
        if (rng.device_only()) {
            // One block of n_points complex values per frequency, starting at 0 for
            // frequency 1 (the layout veers_scaling_kernel already expects).
            auto d_rnd_res = DeviceBuffer<real_t>::alloc(2 * n_points * (n_freqs - 1));
            if (!d_rnd_res) { return Result<MatrixXcr>::error(d_rnd_res.message()); }
            d_rnd = std::move(d_rnd_res).unwrap();
            if (const auto status = fill_philox_noise(reinterpret_cast<real2*>(d_rnd.get()), n_points, n_freqs, 0,
                                                      comp_coh_coeffs.wind_comp, exact_gaussian, rng.seed);
                !status) {
                return Result<MatrixXcr>::error(status.message());
            }
        } else {
            constexpr bool multi_threaded = true;
            auto cg_generator = ComplexGaussianGenerator(rng, n_freqs - 1, n_points, rng_spec.ts_compat, rng_spec.exact_gaussian, multi_threaded);

            auto full_buffer = cg_generator.full_buffer();
            if (rng_spec.ts_compat) {
                full_buffer->transposeInPlace();
            }
            auto d_rnd_res = make_device_buffer(std::span(reinterpret_cast<real_t*>(full_buffer->data()), 2 * full_buffer->size()));
            if (!d_rnd_res) { return Result<MatrixXcr>::error(d_rnd_res.message()); }
            d_rnd = std::move(d_rnd_res).unwrap();
        }

        auto d_fourier_res = DeviceBuffer<real2>::alloc(n_points * n_freqs);
        if (!d_fourier_res) { return Result<MatrixXcr>::error(d_fourier_res.message()); }
        const auto d_fourier = std::move(d_fourier_res).unwrap();

        auto handle_res = CusolverHandle::create();
        if (!handle_res) { return Result<MatrixXcr>::error(handle_res.message()); }
        CusolverHandle handle = std::move(handle_res).unwrap();

        // Parallelism == 0 means automatic.  The CPU path resolves it to all
        // logical cores (utils::get_actual_threads); on the GPU path it means
        // four streams.  Without this, n_streams == 0 makes the frequency loop
        // below advance by zero.
        constexpr unsigned int default_streams = 4;
        const auto n_streams = solver_spec.parallelism == 0 ? default_streams : solver_spec.parallelism;

        std::vector<CudaStream> streams;
        streams.reserve(n_streams);
        for (int i = 0; i < n_streams; ++i) {
            auto stream_res = CudaStream::create();
            if (!stream_res) { return Result<MatrixXcr>::error(stream_res.message()); }
            streams.emplace_back(std::move(stream_res).unwrap());
        }

        dim3 block_2d(16, 16); // or 32, 8 depending on occupancy
        dim3 cuda_grid_2d(
            (n_points + block_2d.x - 1) / block_2d.x, // Grid x dimension covers row i
            (n_points + block_2d.y - 1) / block_2d.y // Grid y dimension covers column j
        );
        constexpr int block_1d = 256;
        int cuda_grid_1d = (static_cast<int>(n_points) + block_1d - 1) / block_1d;


        int potrf_lwork = 0;
        cusolverStatus_t cusolver_status = cusolverDnSpotrf_bufferSize(
            handle.get(), CUBLAS_FILL_MODE_LOWER, static_cast<int>(n_points),
            nullptr, static_cast<int>(n_points), &potrf_lwork
        );
        if (cusolver_status != CUSOLVER_STATUS_SUCCESS) {
            return Result<MatrixXcr>::error(
                fmt::format("cusolverDnSpotrf_bufferSize failed with error code {}",
                            static_cast<int>(cusolver_status))
            );
        }

        std::vector<DeviceBuffer<real_t>> h_mat_pool(n_streams);
        std::vector<DeviceBuffer<int>> info_pool(n_streams);
        std::vector<DeviceBuffer<real_t>> work_pool(n_streams);

        for (int i = 0; i < n_streams; ++i) {
            auto h_mat = DeviceBuffer<real_t>::alloc(n_points * n_points);
            auto info_res = DeviceBuffer<int>::alloc(1);
            auto work_res = DeviceBuffer<real_t>::alloc(potrf_lwork);

            if (!h_mat || !info_res || !work_res) { return Result<MatrixXcr>::error("Failed to allocate device memory for stream pools."); }
            h_mat_pool[i] = std::move(h_mat).unwrap();
            info_pool[i] = std::move(info_res).unwrap();
            work_pool[i] = std::move(work_res).unwrap();
        }


        for (int i_freq = 1; i_freq < nyquist_idx; i_freq += static_cast<int>(n_streams)) {
            int current_batch = static_cast<int>(
                std::min(static_cast<int64_t>(n_streams), nyquist_idx - i_freq)
            );
            for (int j = 0; j < current_batch; ++j) {
                int64 cur_freq_idx = i_freq + j;
                cudaStream_t cur_stream = streams[j].get();

                // Very important: bind the current stream to cuSOLVER, otherwise it will execute serially
                handle.setStream(cur_stream);
                real_t* d_cur_h_mat = h_mat_pool[j].get();
                int* d_cur_info = info_pool[j].get();
                real_t* d_cur_work = work_pool[j].get();
                // Step A: build coherence matrix
                if (comp_coh_coeffs.coh_type == CohModel::iec) {
                    build_coherence_kernel_unified<false><<<cuda_grid_2d, block_2d, 0, cur_stream>>>(
                        freqs[cur_freq_idx], static_cast<int>(n_points),
                        d_points.get(),
                        comp_coh_coeffs.decrement, comp_coh_coeffs.offset, inv_u_hub, comp_coh_coeffs.coh_exp, d_cur_h_mat
                    );
                }
                else if (comp_coh_coeffs.coh_type == CohModel::general) {
                    build_coherence_kernel_unified<true><<<cuda_grid_2d, block_2d, 0, cur_stream>>>(
                        freqs[cur_freq_idx], static_cast<int>(n_points),
                        d_points.get(),
                        comp_coh_coeffs.decrement, comp_coh_coeffs.offset, inv_u_hub, comp_coh_coeffs.coh_exp, d_cur_h_mat
                    );
                }
                else if (comp_coh_coeffs.coh_type == CohModel::api) {
                    build_api_coherence_kernel<<<cuda_grid_2d, block_2d, 0, cur_stream>>>(
                        freqs[cur_freq_idx], static_cast<int>(n_points),
                        d_points.get(),
                        inv_u10, d_cur_h_mat
                    );
                } else {
                    return Result<MatrixXcr>::error("Unknown Coherence model.");
                }

                // Step B: Cholesky decomposition
                cusolverDnSpotrf(
                    handle.get(), CUBLAS_FILL_MODE_LOWER, static_cast<int>(n_points), d_cur_h_mat, static_cast<int>(n_points),
                    d_cur_work, potrf_lwork, d_cur_info
                );

                const real_t* d_cur_noise = d_rnd.get() + (cur_freq_idx - 1) * n_points * 2;
                real2* d_cur_out = d_fourier.get() + cur_freq_idx * n_points;
                veers_scaling_kernel<<<cuda_grid_1d, block_1d, 0, cur_stream>>>(
                    static_cast<int>(n_points),
                    d_cur_h_mat,
                    d_cur_noise ,
                    d_cur_out
                );
            }
            // --- 3.2 Synchronize all streams in the current batch ---
            // Ensure that Cholesky and subsequent kernels in the 4 streams have finished
            for (int i = 0; i < current_batch; ++i) {
                if (const auto err = streams[i].synchronize(); err != cudaSuccess) {
                    return Result<MatrixXcr>::error(
                        fmt::format("Stream sync failed: {} : {}", cudaGetErrorName(err), cudaGetErrorString(err)));
                }
            }
            // --- 3.3 Check whether cuSOLVER in the current batch reported an error ---
            for (int i = 0; i < current_batch; ++i) {
                int h_info = 0;
                if (const auto err = cudaMemcpy(&h_info, info_pool[i].get(), sizeof(int), cudaMemcpyDeviceToHost);
                    err != cudaSuccess) {
                    return Result<MatrixXcr>::error(
                        fmt::format("cudaMemcpy for cuSolver info failed: {} : {}", cudaGetErrorName(err), cudaGetErrorString(err)));
                }
                if (h_info != 0) {
                    return Result<MatrixXcr>::error(
                        fmt::format("cuSOLVER potrf failed at freq index {} with info {}", i_freq + i, h_info)
                    );
                }
            }
        }

        if (const auto err = cudaMemcpy(
            fourier_coeffs.data(),
            d_fourier.get(),
            n_points * n_freqs * sizeof(real2),
            cudaMemcpyDeviceToHost
        ); err != cudaSuccess) {
            return Result<MatrixXcr>::error(
                fmt::format("Failed to copy fourier coeffs back: {} : {}", cudaGetErrorName(err), cudaGetErrorString(err))
            );
        }
        fourier_coeffs.col(dc_idx).setZero();
        fourier_coeffs.col(nyquist_idx).setZero();

        return Result<MatrixXcr>::success(std::move(fourier_coeffs));
    }
}
