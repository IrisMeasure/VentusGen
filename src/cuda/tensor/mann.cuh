// CUDA device implementation of MannTensorDevice for the Mann turbulence tensor,
// including apply_filter, sheared, sheared_sinc, sheared_transform, decomp_sinc, and scaling helpers.
// Device port of the CPU path: it shares the quadrature nodes and the loop order,
// so both backends evaluate the same sum.

#ifndef VENTUSGEN_MANN_CUH
#define VENTUSGEN_MANN_CUH

#include <cuda_runtime.h>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../math_utils.cuh"
#include "../../process/tensor/mann.h"
#include "../../process/tensor/mann_sinc_quadrature.h"


namespace ventusgen::cuda {
    struct MannTensorDevice
    {
        real_t ae_l53;
        real_t gamma;
        real_t l_scale;
        real_t thres;

        real_t ly;
        real_t lz;

        struct ShearState
        {
            real_t k0x, k0y, k0z;
            real_t k0_norm_sq;
            real_t zeta_1, zeta_2;
            real_t c;
        };

        __host__
        MannTensorDevice(const tensor::MannTensor& mann):
        ae_l53(mann.ae_l53), gamma(mann.gamma), l_scale(mann.l_scale), thres(mann.thres), ly(mann.ly), lz(mann.lz)
        {}

        __device__
        Vec3cr apply_filter(const real_t kx, const real_t ky, const real_t kz, const Vec3cr& noise) const
        {
            const auto k_norm_sq = kx * kx + ky * ky + kz * kz;
            if (k_norm_sq == 0.0_r) return Vec3cr{};
            if (k_norm_sq < thres) {
                const Mat3r L = decomp_sinc(kx, ky, kz);
                Vec3cr out{};
                out.entry.a0 = L.entry.a00 * noise.entry.a0;

                out.entry.a1 = L.entry.a10 * noise.entry.a0
                             + L.entry.a11 * noise.entry.a1;

                out.entry.a2 = L.entry.a20 * noise.entry.a0
                             + L.entry.a21 * noise.entry.a1
                             + L.entry.a22 * noise.entry.a2;
                return out;
            }
            // --- High-frequency branch ---
            const auto k_norm = sqrt(k_norm_sq);
            const auto beta = gamma * lifetime_approx(k_norm * l_scale);
            const auto state = compute_shear_state(kx, ky, kz, k_norm_sq, beta);

            const auto k0_norm = sqrt(state.k0_norm_sq);

            // S * r (using k0x, k0y, and k0z from state)
            const auto cross_0 = state.k0z * noise[1] - state.k0y * noise[2];
            const auto cross_1 = -state.k0z * noise[0] + state.k0x * noise[2];
            const auto cross_2 = state.k0y * noise[0] - state.k0x * noise[1];

            // A * w (using zeta_1, zeta_2, and c from state)
            const auto out_0 = cross_0 + state.zeta_1 * cross_2;
            const auto out_1 = cross_1 + state.zeta_2 * cross_2;
            const auto out_2 = state.c * cross_2;

            const auto scale = cal_von_karman_scale(k0_norm);

            return make_vec3cr(scale * out_0, scale * out_1, scale * out_2);
        }

        __device__
        static ShearState compute_shear_state(const real_t kx, const real_t ky, const real_t kz,
                                              const real_t k_norm_sq, const real_t beta)
        {
            const auto k0x = kx;
            const auto k0y = ky;
            const auto k0z = kz + beta * kx;
            const auto k0_norm_sq = k0x * k0x + k0y * k0y + k0z * k0z;

            real_t zeta_1, zeta_2;
            if (kx == 0.0) {
                zeta_1 = -beta;
                zeta_2 = 0.0;
            }
            else {
                const auto kx_sq = kx * kx;
                const auto ky_sq = ky * ky;
                const auto kxy_norm_sq = kx_sq + ky_sq;
                const auto kxy_norm = sqrt(kxy_norm_sq);

                const auto c1 = beta * kx_sq * (k0_norm_sq - 2.0_r * k0z * k0z + beta * kx * k0z)
                    / (k_norm_sq * kxy_norm_sq);
                const auto c2 = ky * k0_norm_sq / (kxy_norm_sq * kxy_norm)
                    * atan2(beta * kx * kxy_norm, k0_norm_sq - k0z * kx * beta);

                const auto ky_over_kx = ky / kx;
                zeta_1 = c1 - ky_over_kx * c2;
                zeta_2 = ky_over_kx * c1 + c2;
            }
            const auto c = k0_norm_sq / k_norm_sq;

            return {.k0x = k0x, .k0y = k0y, .k0z = k0z, .k0_norm_sq = k0_norm_sq, .zeta_1 = zeta_1, .zeta_2 = zeta_2, .c = c};
        }

        __device__
        [[nodiscard]] Mat3r sheared(const real_t kx, const real_t ky, const real_t kz, const real_t k_norm_sq) const
        {
            if (k_norm_sq == 0.0) { return Mat3r{}; }

            const auto k_norm = sqrt(k_norm_sq);
            const auto beta = gamma * lifetime_approx(k_norm * l_scale);
            const auto shear_a_mat = sheared_transform(kx, ky, kz, k_norm_sq, beta);

            const auto k0x = kx;
            const auto k0y = ky;
            const auto k0z = kz + beta * kx;

            // 1. Eliminate redundant calculations
            const real_t k0_norm_sq = k0x * k0x + k0y * k0y + k0z * k0z;
            const auto k0_norm = sqrt(k0_norm_sq);

            const real_t vkm_scale = cal_von_karman_scale(k0_norm);
            const real_t factor = vkm_scale * vkm_scale;

            const real_t z1 = shear_a_mat.entry.a02;
            const real_t z2 = shear_a_mat.entry.a12;
            const real_t c = shear_a_mat.entry.a22;

            // 2. Clean up variables and reuse them directly
            const real_t z1_sq = z1 * z1;
            const real_t z2_sq = z2 * z2;
            const real_t z1z2 = z1 * z2;
            const real_t z1c = z1 * c;
            const real_t z2c = z2 * c;
            const real_t c_sq = c * c;

            const real_t factor_k0_sq = factor * k0_norm_sq;

            const real_t v0 = k0x + z1 * k0z;
            const real_t v1 = k0y + z2 * k0z;
            const real_t v2 = c * k0z;

            // 3. Reuse the variables above for cleaner code
            const real_t r00 = factor_k0_sq * (1.0_r + z1_sq) - factor * (v0 * v0);
            const real_t r01 = factor_k0_sq * z1z2 - factor * (v0 * v1);
            const real_t r02 = factor_k0_sq * z1c - factor * (v0 * v2);

            const real_t r11 = factor_k0_sq * (1.0_r + z2_sq) - factor * (v1 * v1);
            const real_t r12 = factor_k0_sq * z2c - factor * (v1 * v2);

            const real_t r22 = factor_k0_sq * c_sq - factor * (v2 * v2);

            return make_mat3(
                r00, r01, r02,
                r01, r11, r12,
                r02, r12, r22
            );
        }

        __device__
        static real_t sinc_sq(const real_t x)
        {
            if (x == 0.0_r) { return 1.0_r; }
            const real_t s = sin(x) / x;
            return s * s;
        }

        __device__
        Mat3r sheared_sinc(const real_t kx, const real_t ky, const real_t kz) const
        {
            // Same deterministic composite 8-point Gauss-Legendre rule as the CPU
            // path (process/tensor/mann_sinc_quadrature.h): identical nodes, panel
            // edges and loop order, so CPU and CUDA agree to float rounding.
            const real_t y_half = runtime::two_pi / ly;
            const real_t z_half = runtime::two_pi / lz;
            const real_t step = kx < 0.0_r ? -kx : kx;

            real_t y_edges[tensor::sinc_quadrature::max_edges];
            real_t z_edges[tensor::sinc_quadrature::max_edges];
            const int n_y = tensor::sinc_quadrature::make_edges(y_half, -ky, step, y_edges);
            const int n_z = tensor::sinc_quadrature::make_edges(z_half, -kz, step, z_edges);

            Mat3r integral{};
            for (int iy = 0; iy + 1 < n_y; ++iy) {
                const real_t y_mid = 0.5_r * (y_edges[iy] + y_edges[iy + 1]);
                const real_t y_rad = 0.5_r * (y_edges[iy + 1] - y_edges[iy]);
                for (int i = 0; i < tensor::sinc_quadrature::order; ++i) {
                    const real_t y = y_mid + y_rad * tensor::sinc_quadrature::node(i);
                    const real_t w_y = y_rad * tensor::sinc_quadrature::weight(i) * sinc_sq(y * ly / 2.0_r);
                    for (int iz = 0; iz + 1 < n_z; ++iz) {
                        const real_t z_mid = 0.5_r * (z_edges[iz] + z_edges[iz + 1]);
                        const real_t z_rad = 0.5_r * (z_edges[iz + 1] - z_edges[iz]);
                        for (int j = 0; j < tensor::sinc_quadrature::order; ++j) {
                            const real_t z = z_mid + z_rad * tensor::sinc_quadrature::node(j);
                            const real_t shift_y = ky + y;
                            const real_t shift_z = kz + z;
                            const real_t shift_norm_sq = kx * kx + shift_y * shift_y + shift_z * shift_z;
                            const real_t w = w_y * z_rad * tensor::sinc_quadrature::weight(j)
                                           * sinc_sq(z * lz / 2.0_r);
                            integral += w * sheared(kx, shift_y, shift_z, shift_norm_sq);
                        }
                    }
                }
            }
            return (1.22686_r * ly * lz * runtime::inv_two_pi_sq) * integral;
        }

        __device__
        static Mat3r sheared_transform(const real_t kx, const real_t ky, const real_t kz,
                                       const real_t k_norm_sq, const real_t beta)
        {
            if (k_norm_sq == 0.0) { return {}; }
            const auto state = compute_shear_state(kx, ky, kz, k_norm_sq, beta);

            return make_mat3(
                1.0_r, 0.0_r, state.zeta_1,
                0.0_r, 1.0_r, state.zeta_2,
                0.0_r, 0.0_r, state.c
            );
        }

        __device__
        [[nodiscard]] Mat3r decomp_sinc(const real_t kx, const real_t ky, const real_t kz) const
        {
            const Mat3r A = sheared_sinc(kx, ky, kz);

            Mat3r L{};
            const real_t l11 = sqrt(A.entry.a00);
            const real_t l21 = A.entry.a10 / l11;
            const real_t l31 = A.entry.a20 / l11;

            const real_t l22 = sqrt(A.entry.a11 - l21 * l21);
            const real_t l32 = (A.entry.a21 - l31 * l21) / l22;

            const real_t l33 = sqrt(A.entry.a22 - l31 * l31 - l32 * l32);

            // 3. Fill and return the lower triangular matrix
            L.entry.a00 = l11;
            L.entry.a10 = l21;
            L.entry.a20 = l31;
            L.entry.a11 = l22;
            L.entry.a21 = l32;
            L.entry.a22 = l33;
            return L;
        }


        __device__
        static real_t lifetime_approx(const real_t reduced_wavenumber)
        {
            const auto rw = fmax(0.005_r, reduced_wavenumber);
            const auto rw_sq = rw * rw;

            constexpr real_t pn0 = 1.2050983316598936;
            constexpr real_t pn1 = -0.04079766636961979;
            constexpr real_t pn2 = 1.1050803451576134;
            constexpr real_t pd0 = 1.0;
            constexpr real_t pd1 = -0.04103886513006046;
            constexpr real_t pd2 = 1.1050902034670118;

            const auto numer = pn0 + pn1 * rw + pn2 * rw_sq;
            const auto denom = pd0 + pd1 * rw + pd2 * rw_sq;
            return cbrt(sqrt(1.0_r + rw_sq)) / rw * (numer / denom);
        }

        __device__
        [[nodiscard]] real_t cal_von_karman_scale(const real_t k_norm) const
        {
            const real_t rw = l_scale * k_norm;
            const real_t rw_sq = rw * rw;
            const real_t rw_sq1 = 1.0_r + rw_sq;
            const real_t rw_sq1_17_6 = rw_sq1 * rw_sq1 * cbrt(rw_sq1) * sqrt(rw_sq1);
            return 0.5_r * l_scale * l_scale * sqrt(ae_l53 * runtime::inv_pi / rw_sq1_17_6);
        }
    };
}
#endif // VENTUSGEN_MANN_CUH
