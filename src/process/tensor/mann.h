//
// Mann turbulence tensor model for tensor grid processing.
// Defines MannTensor, which evaluates the Mann tensor and its sinc-corrected
// low-wavenumber form, and make_mann_tensor, which constructs it from inputs.
//
// The overall flow (tensor construction, sheared-tensor evaluation and the
// sinc-corrected low-wavenumber form) is ported from the Mann.rs reference
// implementation (MIT; see LICENSES/MIT-Mann.rs.txt) and modified here: the sinc
// correction is evaluated with the deterministic rule in mann_sinc_quadrature.h,
// and the corresponding adaptive integrator is kept below for reference only.

#ifndef VENTUSGEN_PROCESS_TENSOR_MANN_H
#define VENTUSGEN_PROCESS_TENSOR_MANN_H

#include <Eigen/Dense>

#include "../core/aliases.h"
#include "../core/constants.h"
#include "../math/funcs.h"
#include "../grid/tensor_grid.h"
#include "../core/utils.h"
#include "../spectrum/ieckai.h"
#include "../math/integral.h"

#include "mann_sinc_quadrature.h"

namespace ventusgen::tensor {
    struct MannTensor
    {
        real_t ae;
        real_t ae_l53;
        real_t gamma;
        real_t l_scale;
        real_t thres; // (sinc_thres / l_scale) ^ 2

        real_t ly;
        real_t lz;

        struct ShearState
        {
            real_t k0x, k0y, k0z;
            real_t k0_norm_sq;
            real_t zeta_1, zeta_2;
            real_t c;
        };


        MannTensor(real_t ae, real_t l_scale, real_t gamma, real_t sinc_thres, real_t ly, real_t lz):
        ae(ae), ae_l53(ae * pow_comp<5, 3>(l_scale)), gamma(gamma), l_scale(l_scale),
        thres((sinc_thres / l_scale) * (sinc_thres / l_scale)), ly(ly), lz(lz) {}

        Matrix3r operator()(const real_t kx, const real_t ky, const real_t kz) const
        {
            const auto k_norm_sq = kx * kx + ky * ky + kz * kz;
            if (k_norm_sq == 0.0) { return Matrix3r::Zero(); }

            if (k_norm_sq < thres) { return sheared_sinc(kx, ky, kz); }

            return sheared(kx, ky, kz, k_norm_sq);
        }

        [[nodiscard]] Matrix3r matrix_l(const real_t kx, const real_t ky, const real_t kz) const
        {
            const auto k_norm_sq = kx * kx + ky * ky + kz * kz;
            if (k_norm_sq == 0.0) { return Matrix3r::Zero(); }
            if (k_norm_sq < thres) { return decomp_sinc(kx, ky, kz).unwrap(); }

            return decomp(kx, ky, kz, k_norm_sq);
        }

        [[nodiscard]] Vector3cr apply_filter(const real_t kx, const real_t ky, const real_t kz, const Vector3cr& noise) const
        {
            const auto k_norm_sq = kx * kx + ky * ky + kz * kz;
            if (k_norm_sq == 0.0) { return Vector3cr::Zero(); }

            // Low-frequency branch remains unchanged (rarely triggered)
            if (k_norm_sq < thres) {
                const auto l_mat = decomp_sinc(kx, ky, kz).unwrap();
                return l_mat * noise;
            }

            // High-frequency branch: obtain geometric state via shared function to avoid code duplication
            const auto k_norm = std::sqrt(k_norm_sq);
            const auto beta = gamma * lifetime_approx(k_norm * l_scale);
            const auto state = compute_shear_state(kx, ky, kz, k_norm_sq, beta);
            const auto k0_norm = std::sqrt(state.k0_norm_sq);

            // S * r (using k0x, k0y, k0z from state)
            const auto cross_0 = state.k0z * noise(1) - state.k0y * noise(2);
            const auto cross_1 = -state.k0z * noise(0) + state.k0x * noise(2);
            const auto cross_2 = state.k0y * noise(0) - state.k0x * noise(1);

            // A * w (using zeta_1, zeta_2, c from state)
            const auto out_0 = cross_0 + state.zeta_1 * cross_2;
            const auto out_1 = cross_1 + state.zeta_2 * cross_2;
            const auto out_2 = state.c * cross_2;

            const auto scale = cal_von_karman_scale(k0_norm);
            return {scale * out_0, scale * out_1, scale * out_2};
        }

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
                const auto kxy_norm = std::sqrt(kxy_norm_sq);

                const auto c1 = beta * kx_sq * (k0_norm_sq - 2.0_r * k0z * k0z + beta * kx * k0z)
                    / (k_norm_sq * kxy_norm_sq);
                const auto c2 = ky * k0_norm_sq / (kxy_norm_sq * kxy_norm)
                    * std::atan2(beta * kx * kxy_norm, k0_norm_sq - k0z * kx * beta);

                const auto ky_over_kx = ky / kx;
                zeta_1 = c1 - ky_over_kx * c2;
                zeta_2 = ky_over_kx * c1 + c2;
            }
            const auto c = k0_norm_sq / k_norm_sq;

            return {.k0x = k0x, .k0y = k0y, .k0z = k0z, .k0_norm_sq = k0_norm_sq, .zeta_1 = zeta_1, .zeta_2 = zeta_2, .c = c};
        }

        [[nodiscard]] Matrix3r sheared(const real_t kx, const real_t ky, const real_t kz, const real_t k_norm_sq) const
        {
            if (k_norm_sq == 0.0) { return Matrix3r::Zero(); }
            const auto k_norm = std::sqrt(k_norm_sq);
            const auto beta = gamma * lifetime_approx(k_norm * l_scale);
            const auto shear_a_mat = sheared_transform(kx, ky, kz, k_norm_sq, beta);
            const auto k0x = kx;
            const auto k0y = ky;
            const auto k0z = kz + beta * kx;
            const auto k0_norm_sq = k0x * k0x + k0y * k0y + k0z * k0z;
            const auto k0_norm = std::sqrt(k0_norm_sq);

            const real_t vkm_scale = cal_von_karman_scale(k0_norm);
            const real_t factor = vkm_scale * vkm_scale;

            const real_t z1 = shear_a_mat(0, 2);
            const real_t z2 = shear_a_mat(1, 2);
            const real_t c = shear_a_mat(2, 2);

            const real_t z1_sq = z1 * z1;
            const real_t z2_sq = z2 * z2;
            const real_t z1z2 = z1 * z2;
            const real_t z1c = z1 * c;
            const real_t z2c = z2 * c;
            const real_t c_sq = c * c;

            const Matrix3r a_mul_at{{1.0_r + z1_sq, z1z2, z1c}, {z1z2, 1.0_r + z2_sq, z2c}, {z1c, z2c, c_sq}};
            const Vector3r ak0{k0x + z1 * k0z, k0y + z2 * k0z, c * k0z};

            return factor * (k0_norm_sq * a_mul_at - ak0 * ak0.transpose());
        }

        [[nodiscard]] Matrix3r sheared_sinc(const real_t kx, const real_t ky, const real_t kz) const
        {
            // Deterministic composite 8-point Gauss-Legendre (mann_sinc_quadrature.h).
            // The panel edges follow the |kx| scale, so the rule is independent of the
            // box aspect ratio Lx/Ly, and the CUDA path evaluates the exact same sum.
            const real_t y_half = runtime::two_pi / ly;
            const real_t z_half = runtime::two_pi / lz;
            const real_t step = kx < 0.0_r ? -kx : kx;

            real_t y_edges[sinc_quadrature::max_edges];
            real_t z_edges[sinc_quadrature::max_edges];
            const int n_y = sinc_quadrature::make_edges(y_half, -ky, step, y_edges);
            const int n_z = sinc_quadrature::make_edges(z_half, -kz, step, z_edges);

            Matrix3r integral = Matrix3r::Zero();
            for (int iy = 0; iy + 1 < n_y; ++iy) {
                const real_t y_mid = 0.5_r * (y_edges[iy] + y_edges[iy + 1]);
                const real_t y_rad = 0.5_r * (y_edges[iy + 1] - y_edges[iy]);
                for (int i = 0; i < sinc_quadrature::order; ++i) {
                    const real_t y = y_mid + y_rad * sinc_quadrature::node(i);
                    const real_t w_y = y_rad * sinc_quadrature::weight(i) * sinc_sq(y * ly / 2.0_r);
                    for (int iz = 0; iz + 1 < n_z; ++iz) {
                        const real_t z_mid = 0.5_r * (z_edges[iz] + z_edges[iz + 1]);
                        const real_t z_rad = 0.5_r * (z_edges[iz + 1] - z_edges[iz]);
                        for (int j = 0; j < sinc_quadrature::order; ++j) {
                            const real_t z = z_mid + z_rad * sinc_quadrature::node(j);
                            const real_t shift_y = ky + y;
                            const real_t shift_z = kz + z;
                            const auto shift_norm_sq = kx * kx + shift_y * shift_y + shift_z * shift_z;
                            const real_t w =
                                w_y * z_rad * sinc_quadrature::weight(j) * sinc_sq(z * lz / 2.0_r);
                            integral += w * sheared(kx, shift_y, shift_z, shift_norm_sq);
                        }
                    }
                }
            }
            return 1.22686_r * ly * lz * runtime::inv_two_pi_sq * integral;
        }

        // Reference path kept from before the deterministic GL8 rule: the
        // two-dimensional adaptive Simpson integration (tol = 1e-4) that
        // corresponds to the adaptive recurrence of the Mann.rs reference
        // implementation.  It is not called by the production path -- operator(),
        // matrix_l, apply_filter and decomp_sinc all use sheared_sinc() above,
        // because the CUDA backend has no adaptive equivalent and both backends
        // must evaluate the same sum.  Kept so the old behaviour can still be
        // reproduced/compared from the tree.
        [[nodiscard]] Matrix3r sheared_sinc_adaptive(const real_t kx, const real_t ky, const real_t kz) const
        {
            auto func = [this, kx, ky, kz](const real_t y, const real_t z) -> Matrix3r {
                const auto shift_y = ky + y;
                const auto shift_z = kz + z;
                const auto shift_norm_sq = kx * kx + shift_y * shift_y + shift_z * shift_z;
                return sinc_sq(y * ly / 2.0) * sinc_sq(z * lz / 2.0_r) * sheared(kx, shift_y, shift_z, shift_norm_sq);
            };
            const auto y_zero = runtime::two_pi / ly;
            const auto z_zero = runtime::two_pi / lz;
            const auto integral = integral::adaptive_quadrature_2d<Matrix3r>(func, -y_zero, y_zero, -z_zero, z_zero, 1e-4);
            return 1.22686_r * ly * lz * runtime::inv_two_pi_sq * integral;
        }

        [[nodiscard]] Matrix3r decomp(const real_t kx, const real_t ky, const real_t kz,
                                      const real_t k_norm_sq) const
        {
            if (k_norm_sq == 0.0_r) { return Matrix3r::Zero(); }
            const auto k_norm = std::sqrt(k_norm_sq);
            const auto beta = gamma * lifetime_approx(k_norm * l_scale);
            const auto state = compute_shear_state(kx, ky, kz, k_norm_sq, beta);
            const auto scale = cal_von_karman_scale(std::sqrt(state.k0_norm_sq));

            return scale * Matrix3r{
                { state.zeta_1 * state.k0y,             state.k0z - state.zeta_1 * state.k0x,  -state.k0y },
                { state.zeta_2 * state.k0y - state.k0z, -state.zeta_2 * state.k0x,              state.k0x },
                { state.c * state.k0y,                  -state.c * state.k0x,                   0.0_r     }
            };
        }


        [[nodiscard]] Result<Matrix3r> decomp_sinc(const real_t kx, const real_t ky, const real_t kz) const
        {
            const auto tensor_sinc = sheared_sinc(kx, ky, kz);

            const auto llt = tensor_sinc.llt();
            if (llt.info() != Eigen::Success) {
                return Result<Matrix3r>::error(fmt::format("For angular wavenumbers kx = {}, ky = {}, kz = {}, "
                                                          "Cholesky decomposition in sinc correction failed.", kx, ky, kz));
            }
            return Result<Matrix3r>::success(llt.matrixL());
        }

        static real_t lifetime_approx(const real_t reduced_wavenumber)
        {
            const auto rw = std::max(0.005_r, reduced_wavenumber);
            const auto rw_sq = rw * rw;

            constexpr real_t pn0 = 1.2050983316598936;
            constexpr real_t pn1 = -0.04079766636961979;
            constexpr real_t pn2 = 1.1050803451576134;
            constexpr real_t pd0 = 1.0;
            constexpr real_t pd1 = -0.04103886513006046;
            constexpr real_t pd2 = 1.1050902034670118;

            const auto numer = pn0 + pn1 * rw + pn2 * rw_sq;
            const auto denom = pd0 + pd1 * rw + pd2 * rw_sq;

            return pow_comp<1, 6>(1.0_r + rw_sq) / rw * (numer / denom);
        }

        static Matrix3r sheared_transform(const real_t kx, const real_t ky, const real_t kz,
                                          const real_t k_norm_sq, const real_t beta)
        {
            if (k_norm_sq == 0.0) { return Matrix3r::Zero(); }
            const auto state = compute_shear_state(kx, ky, kz, k_norm_sq, beta);
            return Matrix3r{
                {1.0_r, 0.0_r, state.zeta_1},
                {0.0_r, 1.0_r, state.zeta_2},
                {0.0_r, 0.0_r, state.c}
            };
        }

        [[nodiscard]] real_t cal_von_karman_scale(const real_t k_norm) const
        {
            const real_t rw = l_scale * k_norm;
            const real_t rw_sq = rw * rw;
            return 0.5_r * l_scale * l_scale * std::sqrt(ae_l53 * runtime::inv_pi * pow_comp<-17, 6>(1.0_r + rw_sq));
        }
    };

    inline MannTensor make_mann_tensor(const InputParameters& inputs, const grid::TensorGrid& tensor_grid)
    {
        const auto& mann = inputs.mann_parameters;

        const auto ae = utils::as_real(mann.ae);
        const auto l_scale = utils::as_real(mann.l_scale);
        const auto gamma = utils::as_real(mann.gamma);
        const auto sinc_thres = utils::as_real(mann.sinc_thres);

        return {ae, l_scale, gamma, sinc_thres, tensor_grid.ly, tensor_grid.lz};
    }
}

#endif // VENTUSGEN_PROCESS_TENSOR_MANN_H
