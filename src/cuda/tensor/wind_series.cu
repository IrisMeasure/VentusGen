#include "wind_series.cuh"

#include <curand_kernel.h>
#include <curand_normal.h>
#include <cufft.h>

#include "mann.cuh"
#include "../utils.cuh"
#include "../error_handler.cuh"

#include "../../result/result.h"
#include "../../process/grid/tensor_grid.h"
#include "../../rng/complex_gaussian_generator.h"
#include "../../process/tensor/mann.h"


namespace ventusgen::cuda {
    // Single kernel: produce c2r half-spectrum coefficients satisfying 3D Hermitian symmetry.
    // Each thread owns and writes exactly one row => no races, no pre-zeroing, coalesced sequential writes.
    // Preconditions: apply_filter already handles the sinc branch and returns zero for k = 0.
    __global__ void prepare_c2r_coeffs(
        const MannTensorDevice tensor,
        const real_t* __restrict__ d_kxs,
        const real_t* __restrict__ d_kys,
        const real_t* __restrict__ d_kzs,
        real2* __restrict__ d_output, // [3][n_wave_numbers]，comp-major
        const int n_kxs, const int n_kys, const int n_kzs,
        const int nz, // real-space z size; even nz implies a z-Nyquist fold plane
        const int n_wave_numbers,
        const std::uint64_t seed,
        const real_t fft_scale)
    {
        const unsigned int idx = blockIdx.x * blockDim.x + threadIdx.x;
        if (idx >= n_wave_numbers) return;
        const auto i_kz = idx % n_kzs;
        const auto i_ky = (idx / n_kzs) % n_kys;
        const auto i_kx = idx / (n_kys * n_kzs);

        // ---------- Fold test: the kz = 0 plane, plus the z-Nyquist plane when nz is even ----------
        // For odd nz, 2*i_kz never equals nz, so the second condition is naturally false (same test as the CPU version)
        const bool is_fold = (i_kz == 0) || (nz == 2 * i_kz);

        // Representative index and noise counter: an interior point is its own representative; a fold point uses the lexicographically smaller of (i,j) and its mirror
        int64 r_kx = i_kx, r_ky = i_ky;
        bool self_c = false, is_rep = true;

        if (is_fold) {
            // Mirror that flips both x and y; (n-i)%n is correct for both i=0 and i=Nyquist
            const int64 pkx = (i_kx == 0) ? 0 : n_kxs - i_kx;
            const int64 pky = (i_ky == 0) ? 0 : n_kys - i_ky;

            // Self-conjugate points: (0,0), x-Nyquist, y-Nyquist and their combinations (when nx, ny are even); the generic test covers all of them
            self_c = (pkx == i_kx) && (pky == i_ky);
            is_rep = self_c || (i_kx < pkx) || (i_kx == pkx && i_ky < pky);

            r_kx = (i_kx < pkx) ? i_kx : pkx; // both are equal on a tie
            r_ky = (i_kx == pkx)
                       ? ((i_ky < pky) ? i_ky : pky) // lexicographic order:
                       : ((i_kx < pkx) ? i_ky : pky);
        }
        const int64 r_flat = (r_kx * n_kys + r_ky) * n_kzs + i_kz; // both sides of a mirror pair compute the same r_flat

        // ---------- Noise: Philox, counter = flattened representative index ----------
        // Same discipline as the CPU cg_generator.fill(..., i): the noise depends only on the index,
        // not on the thread count / blockDim / launch configuration; both sides of a mirror pair generate identical noise
        curandStatePhilox4_32_10_t state;
        curand_init(seed, static_cast<unsigned long long>(r_flat), 0, &state);

#ifdef USE_DOUBLE
        const auto [re0, im0] = curand_normal2_double(&state);
        const auto [re1, im1] = curand_normal2_double(&state);
        const auto [re2, im2] = curand_normal2_double(&state);
#else
        const auto [re0, im0] = curand_normal2(&state);
        const auto [re1, im1] = curand_normal2(&state);
        const auto [re2, im2] = curand_normal2(&state);
#endif
        Vec3cr rnd{};
        rnd.entry.a0 = Complex{.re = re0 * runtime::inv_sqrt2, .im = im0 * runtime::inv_sqrt2};
        rnd.entry.a1 = Complex{.re = re1 * runtime::inv_sqrt2, .im = im1 * runtime::inv_sqrt2};
        rnd.entry.a2 = Complex{.re = re2 * runtime::inv_sqrt2, .im = im2 * runtime::inv_sqrt2};
        // Aligns with the CPU convention: real and imaginary parts are each N(0, 1/2) (the reference kernel uses inv_sqrt2 for exactly this; keep it)

        // ---------- Self-conjugate points: sqrt(2)*Re ~ N(0,1), compensating for the discarded imaginary energy ----------
        // L is a real matrix => real in, real out, so that row satisfies the real-spectrum constraint automatically
        if (self_c) {
            rnd.entry.a0 = Complex{.re = runtime::sqrt2 * rnd.entry.a0.re, .im = 0};
            rnd.entry.a1 = Complex{.re = runtime::sqrt2 * rnd.entry.a1.re, .im = 0};
            rnd.entry.a2 = Complex{.re = runtime::sqrt2 * rnd.entry.a2.re, .im = 0};
        }

        // ---------- Filtering: fold points are evaluated at the representative k ----------
        // Bit-for-bit equivalent to the CPU two-write logic (the CPU also evaluates once, at the rep k),
        // so no parity assumption about L(-k) is needed; both sides of a mirror pair recompute redundantly and each writes its own row => no races
        const Vec3cr v = tensor.apply_filter(d_kxs[r_kx], d_kys[r_ky], d_kzs[i_kz], rnd);

        // ---------- Write-out: rep writes v, mirror writes conj(v); the linear scaling is moved to the exit (equivalent) ----------
        const real_t sr = fft_scale;
        const real_t si = fft_scale * (is_rep ? 1.0_r : -1.0_r); // select, no real branch
        d_output[u_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a0.re, .y = si * v.entry.a0.im};
        d_output[v_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a1.re, .y = si * v.entry.a1.im};
        d_output[w_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a2.re, .y = si * v.entry.a2.im};
        // k = 0 origin: apply_filter returns zero for k^2 == 0 => the DC row is automatically zero, matching the CPU explicit zeroing
    }


    __global__ void prepare_c2r_coeffs_given_noise(
        const MannTensorDevice tensor,
        const real_t* __restrict__ d_kxs,
        const real_t* __restrict__ d_kys,
        const real_t* __restrict__ d_kzs,
        const real_t* __restrict__ d_noise_re,
        const real_t* __restrict__ d_noise_im,
        real2* __restrict__ d_output, // [3][n_wave_numbers]，comp-major
        const int n_kxs, const int n_kys, const int n_kzs,
        const int nz, // real-space z size; even nz implies a z-Nyquist fold plane
        const int n_wave_numbers,
        const real_t fft_scale)
    {
        const unsigned int idx = blockIdx.x * blockDim.x + threadIdx.x;
        if (idx >= n_wave_numbers) return;
        const auto i_kz = idx % n_kzs;
        const auto i_ky = (idx / n_kzs) % n_kys;
        const auto i_kx = idx / (n_kys * n_kzs);

        // ---------- Fold test: the kz = 0 plane, plus the z-Nyquist plane when nz is even ----------
        // For odd nz, 2*i_kz never equals nz, so the second condition is naturally false (same test as the CPU version)
        const bool is_fold = (i_kz == 0) || (nz == 2 * i_kz);

        // Representative index and noise counter: an interior point is its own representative; a fold point uses the lexicographically smaller of (i,j) and its mirror
        int64 r_kx = i_kx, r_ky = i_ky;
        bool self_c = false, is_rep = true;

        if (is_fold) {
            // Mirror that flips both x and y; (n-i)%n is correct for both i=0 and i=Nyquist
            const int64 pkx = (i_kx == 0) ? 0 : n_kxs - i_kx;
            const int64 pky = (i_ky == 0) ? 0 : n_kys - i_ky;

            // Self-conjugate points: (0,0), x-Nyquist, y-Nyquist and their combinations (when nx, ny are even); the generic test covers all of them
            self_c = (pkx == i_kx) && (pky == i_ky);
            is_rep = self_c || (i_kx < pkx) || (i_kx == pkx && i_ky < pky);

            r_kx = (i_kx < pkx) ? i_kx : pkx; // both are equal on a tie
            r_ky = (i_kx == pkx)
                       ? ((i_ky < pky) ? i_ky : pky) // lexicographic order:
                       : ((i_kx < pkx) ? i_ky : pky);
        }

        const int64 r_flat = (r_kx * n_kys + r_ky) * n_kzs + i_kz; // both sides of a mirror pair compute the same r_flat

        const auto re0 = d_noise_re[wind_comps * r_flat + u_comp], im0 = d_noise_im[wind_comps * r_flat + u_comp];
        const auto re1 = d_noise_re[wind_comps * r_flat + v_comp], im1 = d_noise_im[wind_comps * r_flat + v_comp];
        const auto re2 = d_noise_re[wind_comps * r_flat + w_comp], im2 = d_noise_im[wind_comps * r_flat + w_comp];

        Vec3cr rnd{};
        rnd.entry.a0 = Complex{.re = re0 * runtime::inv_sqrt2, .im = im0 * runtime::inv_sqrt2};
        rnd.entry.a1 = Complex{.re = re1 * runtime::inv_sqrt2, .im = im1 * runtime::inv_sqrt2};
        rnd.entry.a2 = Complex{.re = re2 * runtime::inv_sqrt2, .im = im2 * runtime::inv_sqrt2};

        // ---------- Self-conjugate points: sqrt(2)*Re ~ N(0,1), compensating for the discarded imaginary energy ----------
        // L is a real matrix => real in, real out, so that row satisfies the real-spectrum constraint automatically
        if (self_c) {
            rnd.entry.a0 = Complex{.re = runtime::sqrt2 * rnd.entry.a0.re, .im = 0};
            rnd.entry.a1 = Complex{.re = runtime::sqrt2 * rnd.entry.a1.re, .im = 0};
            rnd.entry.a2 = Complex{.re = runtime::sqrt2 * rnd.entry.a2.re, .im = 0};
        }

        // ---------- Filtering: fold points are evaluated at the representative k ----------
        // Bit-for-bit equivalent to the CPU two-write logic (the CPU also evaluates once, at the rep k),
        // so no parity assumption about L(-k) is needed; both sides of a mirror pair recompute redundantly and each writes its own row => no races
        const Vec3cr v = tensor.apply_filter(d_kxs[r_kx], d_kys[r_ky], d_kzs[i_kz], rnd);

        const real_t sr = fft_scale;
        const real_t si = fft_scale * (is_rep ? 1.0_r : -1.0_r); // select, no real branch
        d_output[u_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a0.re, .y = si * v.entry.a0.im};
        d_output[v_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a1.re, .y = si * v.entry.a1.im};
        d_output[w_comp * n_wave_numbers + idx] = real2{.x = sr * v.entry.a2.re, .y = si * v.entry.a2.im};
    }

      __global__ void transpose_3d(const real_t* __restrict__ input,
                                   real_t* __restrict__ output,
                                   const int nx, const int ny, const int nz,
                                   const int order0, const int order1, const int order2)
    {
        const int s2 = static_cast<int>((order2 == 0) ? nx : (order2 == 1) ? ny : nz);
        const int s1 = static_cast<int>((order1 == 0) ? nx : (order1 == 1) ? ny : nz);
        const int idx = int(blockIdx.x) * int(blockDim.x) + int(threadIdx.x);
        if (idx >= nx * ny * nz) return;
        const int out_c2 = idx % s2;
        const int rem    = idx / s2;
        const int out_c1 = rem % s1;
        const int out_c0 = rem / s1;
        // Inverse mapping: register ternary instead of a dynamic index array; avoids local memory
        const int in_c0 = (order0 == 0) ? out_c0 : (order1 == 0) ? out_c1 : out_c2;
        const int in_c1 = (order0 == 1) ? out_c0 : (order1 == 1) ? out_c1 : out_c2;
        const int in_c2 = (order0 == 2) ? out_c0 : (order1 == 2) ? out_c1 : out_c2;
        const int in_idx = (in_c0 * ny + in_c1) * nz + in_c2;  // addressing stays in int64
        output[idx] = input[in_idx];
    }

    cufftResult exec_c2r(cufftHandle plan, cufftComplex* in, cufftReal* out) {
        return cufftExecC2R(plan, in, out);
    }
    cufftResult exec_c2r(cufftHandle plan, cufftDoubleComplex* in, cufftDoubleReal* out) {
        return cufftExecZ2D(plan, in, out);
    }

    // template <SpectralTensorFunctor TensorFunctor>
    Result<MatrixXr> build_wind_series_tensor(const tensor::MannTensor& tensor, const grid::TensorGrid& grid,
                                                  const std::variant<RNG* const, std::uint64_t> rnd_strategy, std::array<int, 3> order = {0, 1, 2})
    {

        const int nx = static_cast<int>(grid.nx);
        const int ny = static_cast<int>(grid.ny);
        const int nz = static_cast<int>(grid.nz);
        if (static_cast<int64>(nx) * ny * nz > std::numeric_limits<int>::max()) {
            return Result<MatrixXr>::error("For CUDA version, nx * ny * nz must not exceed int32 max = 2 ^ 31 - 1.");
        }
        const auto n_spatial_points = nx * ny * nz;

        const auto& kxs = grid.kxs;
        const auto& kys = grid.kys;
        const auto& kzs = grid.kzs;

        const int n_kxs = static_cast<int>(kxs.size());
        const int n_kys = static_cast<int>(kys.size());
        const int n_kzs = static_cast<int>(kzs.size());
        const auto n_wave_numbers = n_kxs * n_kys * n_kzs;

        const std::array<int, 3> legal_perm = {0, 1, 2};
        if (!(std::is_permutation(order.begin(), order.end(), legal_perm.begin()))) {
            return Result<MatrixXr>::error("Parameter [order] must be a permutation of {0, 1, 2}.");
        }

        const auto d_tensor = MannTensorDevice(tensor);

        auto d_kxs_res = make_device_buffer(std::span{kxs.data(), static_cast<size_t>(kxs.size())});
        if (!d_kxs_res) { return Result<MatrixXr>::error(fmt::format("Could not allocate device_buffer for kxs: {}", d_kxs_res.message())); }
        const auto d_kxs = std::move(d_kxs_res).unwrap();

        auto d_kys_res = make_device_buffer(std::span{kys.data(), static_cast<size_t>(kys.size())});
        if (!d_kys_res) { return Result<MatrixXr>::error(fmt::format("Could not allocate device_buffer for kys: {}", d_kys_res.message())); }
        const auto d_kys = std::move(d_kys_res).unwrap();

        auto d_kzs_res = make_device_buffer(std::span{kzs.data(), static_cast<size_t>(kzs.size())});
        if (!d_kzs_res) { return Result<MatrixXr>::error(fmt::format("Could not allocate device_buffer for kzs: {}", d_kzs_res.message())); }
        const auto d_kzs = std::move(d_kzs_res).unwrap();

        auto d_coeffs_res = make_device_buffer<real2>(n_wave_numbers * wind_comps);
        if (!d_coeffs_res) {
            return Result<MatrixXr>::error(fmt::format("Could not allocate device_buffer for Fourier coeffs: {}", d_coeffs_res.message()));
        }
        auto d_coeffs = std::move(d_coeffs_res).unwrap();

        constexpr auto two_pi_cb = runtime::two_pi * runtime::two_pi * runtime::two_pi;
        const auto fft_scale = std::sqrt(two_pi_cb / (grid.lx * grid.ly * grid.lz));

        constexpr int threads_per_block = 256;
        const int wave_number_blocks = 1 + (n_wave_numbers  - 1) / threads_per_block;

        if (std::holds_alternative<std::uint64_t>(rnd_strategy)) {
            const auto seed = std::get<std::uint64_t>(rnd_strategy);
            prepare_c2r_coeffs<<<wave_number_blocks, threads_per_block>>>(d_tensor, d_kxs.get(), d_kys.get(), d_kzs.get(), d_coeffs.get(),
                                                                      n_kxs, n_kys, n_kzs, nz, n_wave_numbers, seed, fft_scale);
        }
        else {
            auto const rng_ptr = std::get<RNG* const>(rnd_strategy);
            VectorXr re(wind_comps * n_wave_numbers);
            VectorXr im(wind_comps * n_wave_numbers);
            Ziggurat zig(*rng_ptr);
            const auto re_span = std::span{re.data(), static_cast<size_t>(re.size())};
            const auto im_span = std::span{im.data(), static_cast<size_t>(im.size())};
            zig.fill(re_span);
            zig.fill(im_span);

            auto d_re_res = make_device_buffer(re_span);
            if (!d_re_res) {
                return Result<MatrixXr>::error(fmt::format(
                    "Could not allocate device_buffer for real parts of complex Gaussian random numbers: {}", d_re_res.message()));
            }
            const auto d_re = std::move(d_re_res).unwrap();

            auto d_im_res = make_device_buffer(im_span);
            if (!d_im_res) {
                return Result<MatrixXr>::error(fmt::format(
                    "Could not allocate device_buffer for imaginary parts of complex Gaussian random numbers: {}", d_im_res.message()));
            }
            const auto d_im = std::move(d_im_res).unwrap();
            prepare_c2r_coeffs_given_noise<<<wave_number_blocks, threads_per_block>>>(d_tensor, d_kxs.get(), d_kys.get(), d_kzs.get(),
                                                                                    d_re.get(), d_im.get(), d_coeffs.get(), n_kxs, n_kys, n_kzs,
                                                                                    nz,
                                                                                    n_wave_numbers, fft_scale);
        }

        if (const cudaError_t err = cudaPeekAtLastError(); err != cudaSuccess) {
            return Result<MatrixXr>::error(fmt::format("perpare_c2r_coeffs launch failed: {}", cudaGetErrorString(err)));
        }

        const auto d_coeffs_ptr = d_coeffs.get();
        auto d_u_in_ptr = d_coeffs_ptr + u_comp * n_wave_numbers;
        auto d_v_in_ptr = d_coeffs_ptr + v_comp * n_wave_numbers;
        auto d_w_in_ptr = d_coeffs_ptr + w_comp * n_wave_numbers;

        auto d_u_out_res = make_device_buffer<real_t>(n_spatial_points);
        if (!d_u_out_res) {
            return Result<MatrixXr>::error(fmt::format("Could not allocate device_buffer for u_out: {}", d_u_out_res.message()));
        }
        auto d_u_out = std::move(d_u_out_res).unwrap();

        auto d_u_out_ptr = d_u_out.get();
        auto d_v_out_ptr = d_u_in_ptr;
        auto d_w_out_ptr = d_v_in_ptr;


        cufftHandle plan;

        constexpr bool is_float = std::is_same_v<real_t, float>;
        constexpr cufftType fft_type = is_float ? CUFFT_C2R : CUFFT_Z2D;
        using fft_complex_t = std::conditional_t<is_float, cufftComplex, cufftDoubleComplex>;
        using fft_real_t = std::conditional_t<is_float, cufftReal, cufftDoubleReal>;

        if (const cufftResult cufft_result_plan =
                cufftPlan3d(&plan, static_cast<int>(nx), static_cast<int>(ny), static_cast<int>(nz), fft_type);
            cufft_result_plan != CUFFT_SUCCESS) {
            return Result<MatrixXr>::error(fmt::format("cufftPlan3d failed: {}", get_cufft_error_string(cufft_result_plan)));
        }

        auto fft_tasks = {
            std::make_tuple(reinterpret_cast<fft_complex_t*>(d_u_in_ptr), reinterpret_cast<fft_real_t*>(d_u_out_ptr), u_comp),
            std::make_tuple(reinterpret_cast<fft_complex_t*>(d_v_in_ptr), reinterpret_cast<fft_real_t*>(d_v_out_ptr), v_comp),
            std::make_tuple(reinterpret_cast<fft_complex_t*>(d_w_in_ptr), reinterpret_cast<fft_real_t*>(d_w_out_ptr), w_comp)
        };

        for (const auto& [in_ptr, out_ptr, i_comp] : fft_tasks) {
            if (const auto res = exec_c2r(plan, in_ptr, out_ptr); res != CUFFT_SUCCESS) {
                std::string err_msg = fmt::format("cufftExecC2R failed for the {}-component: {}", comp_char[i_comp],
                                                  get_cufft_error_string(res));
                if (const auto destroy_res = cufftDestroy(plan); destroy_res != CUFFT_SUCCESS) {
                    err_msg += fmt::format("\ncufftDestroy failed: {}", get_cufft_error_string(destroy_res));
                }
                return Result<MatrixXr>::error(err_msg);
            }
        }

        if (const auto destroy_res = cufftDestroy(plan); destroy_res != CUFFT_SUCCESS) {
            return Result<MatrixXr>::error(fmt::format("cufftDestroy failed after execution: {}", get_cufft_error_string(destroy_res)));
        }

        MatrixXr vel_ts_full(nx, wind_comps * ny * nz);

        auto d_transposed_u_ptr = d_u_in_ptr;
        auto d_transposed_v_ptr = d_v_in_ptr;
        auto d_transposed_w_ptr = d_w_in_ptr;

        auto transpose_tasks = {
            std::make_tuple(reinterpret_cast<real_t*>(d_w_out_ptr), reinterpret_cast<real_t*>(d_transposed_w_ptr), w_comp),
            std::make_tuple(reinterpret_cast<real_t*>(d_v_out_ptr), reinterpret_cast<real_t*>(d_transposed_v_ptr), v_comp),
            std::make_tuple(reinterpret_cast<real_t*>(d_u_out_ptr), reinterpret_cast<real_t*>(d_transposed_u_ptr), u_comp),
        };

        const int spatial_point_block = 1 + (n_spatial_points - 1) / threads_per_block;

        // If no permutation is needed (order = {0, 1, 2}), this is essentially a sequential coalesced write; the overhead is negligible
        for (const auto& [out_ptr, transpose_ptr, i_comp_rev] : transpose_tasks) {
            transpose_3d<<<spatial_point_block, threads_per_block>>>(out_ptr, transpose_ptr, nx, ny, nz, order[0], order[1], order[2]);
            if (const cudaError_t err = cudaPeekAtLastError(); err != cudaSuccess) {
                    return Result<MatrixXr>::error(fmt::format("transpose_3d launch failed for {}-component: {}", comp_char[i_comp_rev],
                                                               cudaGetErrorString(err)));
            }

        }

        auto post_fft_tasks = {
            std::make_pair(reinterpret_cast<real_t*>(d_transposed_u_ptr), u_comp),
            std::make_pair(reinterpret_cast<real_t*>(d_transposed_v_ptr), v_comp),
            std::make_pair(reinterpret_cast<real_t*>(d_transposed_w_ptr), w_comp)
        };

        if (const cudaError_t err = cudaDeviceSynchronize(); err != cudaSuccess) {
            return Result<MatrixXr>::error(fmt::format("CUDA Device Synchronize failed: {}", cudaGetErrorString(err)));
        }

        for (const auto& [out_ptr, i_comp] : post_fft_tasks) {
            if (const cudaError_t err = cudaMemcpy(
                    vel_ts_full.data() + i_comp * n_spatial_points,
                    out_ptr, n_spatial_points * sizeof(real_t), cudaMemcpyDeviceToHost);
                err != cudaSuccess) {
                return Result<MatrixXr>::error(fmt::format("cudaMemcpy failed for the {}-component: {}", comp_char[i_comp],
                                                           cudaGetErrorString(err)));
            }
        }

        return Result<MatrixXr>::success(std::move(vel_ts_full));
    }
}
