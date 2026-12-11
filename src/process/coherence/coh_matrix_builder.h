//
// Builds coherence matrices for IEC, general, and API models using cal_decay_rate and build_*_coh_matrix.

#ifndef VENTUSGEN_PROCESS_COHERENCE_COH_MATRIX_BUILDER_H
#define VENTUSGEN_PROCESS_COHERENCE_COH_MATRIX_BUILDER_H

#include "base.h"
#include "coh_lookup.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"

namespace ventusgen::cpsd {
    inline real_t cal_decay_rate(const real_t f, const CompCohCoeffs &coh_coeffs) {
        const real_t a = coh_coeffs.decrement;
        const real_t b = coh_coeffs.offset;
        const real_t u_hub = coh_coeffs.u_hub;
        return -a * std::sqrt(f * f / (u_hub * u_hub) + b * b);
    }

    inline void build_iec_coh_buffer(const real_t decay_rate, const CohLookup& lookup, MatrixXr &rr_coh_buffer) {
        const int64 num_y = lookup.num_y;
        const int64 num_z = lookup.num_z;
        eigen_assert(rr_coh_buffer.rows() == num_y && rr_coh_buffer.cols() == num_z);

        for (int64 iz = 0; iz < num_z; ++iz) {
            for (int64 iy = 0; iy < num_y; ++iy) {
                if (iy == 0 && iz == 0) {
                    rr_coh_buffer(0, 0) = 1.0_r;
                    continue;
                }
                const real_t exponent = decay_rate * lookup.rr_dist(iy, iz);
                rr_coh_buffer(iy, iz) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }
    }

    inline void build_iec_coh_matrix(const real_t decay_rate, const CohLookup& lookup, MatrixXr &rr_coh_buffer,
                                     MatrixXr &coh) {
        const int64 num_y = lookup.num_y;
        const int64 num_z = lookup.num_z;
        const int64 num_dis = lookup.num_dis;
        const int64 num_reg = lookup.num_reg;
        const auto &dr_dist = lookup.dr_dist;
        const auto &dd_dist = lookup.dd_dist;

        build_iec_coh_buffer(decay_rate, lookup, rr_coh_buffer);

        coh.diagonal().setConstant(1.0_r);

        // Optimized Block 1
        int64 r1 = 0;
        // Point order is iz*num_y + iy (iz outer).  The discrete blocks below
        // already use that order; the regular-regular block must use it too,
        // otherwise the matrix is not a consistent permutation and loses
        // positive definiteness when a discrete point is present.
        for (int64 iz1 = 0; iz1 < num_z; ++iz1) {
            for (int64 iy1 = 0; iy1 < num_y; ++iy1) {
                int64 r2 = r1 + 1;
                for (int64 iz2 = iz1; iz2 < num_z; ++iz2) {
                    // Determine the starting point of iy2 to avoid recomputing the lower half where r2 <= r1
                    const int64 start_iy2 = (iz2 == iz1) ? (iy1 + 1) : 0;
                    for (int64 iy2 = start_iy2; iy2 < num_y; ++iy2) {
                        const int64 d_iy = std::abs(iy2 - iy1);
                        const int64 d_iz = iz2 - iz1;
                        coh(r2, r1) = rr_coh_buffer(d_iy, d_iz);
                        ++r2;
                    }
                }
                ++r1;
            }
        }

        // --- 2. Fill the Discrete-Reg block ---
        for (int64 r = 0; r < num_reg; ++r) {
            for (int64 d = 0; d < num_dis; ++d) {
                const real_t exponent = decay_rate * dr_dist(d, r);
                coh(num_reg + d, r) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }

        // --- 3. Fill the Discrete-Discrete block ---
        for (int64 d1 = 0; d1 < num_dis; ++d1) {
            const int64 g1 = num_reg + d1;
            for (int64 d2 = d1 + 1; d2 < num_dis; ++d2) {
                const int64 g2 = num_reg + d2;
                const real_t exponent = decay_rate * dd_dist(d2, d1);
                coh(g2, g1) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }
    }

    inline void build_general_coh_matrix(const real_t decay_rate,  const CohLookup& lookup, MatrixXr& coh)
    {
        const int64 num_reg = lookup.num_reg;
        const int64 num_dis = lookup.num_dis;
        const int64 num_y = lookup.num_y;
        const int64 num_z = lookup.num_z;

        coh.diagonal().setConstant(1.0_r);

        // Optimized Block 1
        int64 r1 = 0;
        for (int64 iz1 = 0; iz1 < num_z; ++iz1) {
            for (int64 iy1 = 0; iy1 < num_y; ++iy1) {
                int64 r2 = r1 + 1;
                for (int64 iz2 = iz1; iz2 < num_z; ++iz2) {
                    const int64 start_iy2 = (iz2 == iz1) ? (iy1 + 1) : 0;
                    for (int64 iy2 = start_iy2; iy2 < num_y; ++iy2) {
                        const int64 d_iy = std::abs(iy2 - iy1);
                        const int64 d_iz = iz2 - iz1;
                        const real_t dist_pow = lookup.rr_dist_pow(d_iy, d_iz);
                        const real_t zm_pow = lookup.rr_zm_pow(iz1 + iz2);
                        const real_t exponent = decay_rate * dist_pow * zm_pow;
                        coh(r2, r1) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
                        ++r2;
                    }
                }
                ++r1;
            }
        }

        for (int64 r = 0; r < num_reg; ++r) {
            for (int64 d = 0; d < num_dis; ++d) {
                const real_t dist_pow = lookup.dr_dist_pow(d, r);
                const real_t zm_pow = lookup.dr_zm_pow(d, r);
                const real_t exponent = decay_rate * dist_pow * zm_pow;
                coh(num_reg + d, r) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }

        for (int64 d1 = 0; d1 < num_dis; ++d1) {
            const int64 g1 = num_reg + d1;
            for (int64 d2 = d1 + 1; d2 < num_dis; ++d2) {
                const int64 g2 = num_reg + d2;
                const real_t dist_pow = lookup.dd_dist_pow(d2, d1);
                const real_t zm_pow = lookup.dd_zm_pow(d2, d1);
                const real_t exponent = decay_rate * dist_pow * zm_pow;
                coh(g2, g1) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }
    }

    inline void build_api_coh_matrix(const real_t f, const real_t u10, const CohLookup& lookup, MatrixXr& coh)
    {
        const int64 num_reg = lookup.num_reg;
        const int64 num_dis = lookup.num_dis;
        const int64 num_y = lookup.num_y;
        const int64 num_z = lookup.num_z;

        const auto fy = std::pow(f, 0.92_r);
        const auto fz = std::pow(f, 0.85_r);

        coh.diagonal().setConstant(1.0_r);

        // Optimized Block 1
        int64 r1 = 0;
        for (int64 iz1 = 0; iz1 < num_z; ++iz1) {
            for (int64 iy1 = 0; iy1 < num_y; ++iy1) {
                int64 r2 = r1 + 1;
                for (int64 iz2 = iz1; iz2 < num_z; ++iz2) {
                    const int64 start_iy2 = (iz2 == iz1) ? (iy1 + 1) : 0;
                    for (int64 iy2 = start_iy2; iy2 < num_y; ++iy2) {
                        const auto abs_y_diff_pow = lookup.rr_abs_diff_pow_q[y_coord](std::abs(iy2 - iy1));
                        const auto zij_idx = iz1 * num_z + iz2;
                        const auto abs_z_diff_pow = lookup.rr_abs_diff_pow_q[z_coord](iz2 - iz1);
                        const auto zij_coeff_on_y = lookup.rr_zij_coeffs[y_coord](zij_idx);
                        const auto zij_coeff_on_z = lookup.rr_zij_coeffs[z_coord](zij_idx);
                        const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                        const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                        const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                        coh(r2, r1) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
                        ++r2;
                    }
                }
                ++r1;
            }
        }

        for (int64 r = 0; r < num_reg; ++r) {
            for (int64 d = 0; d < num_dis; ++d) {
                // todo: this can actually be merged in advance, but it has not been done yet
                const auto abs_y_diff_pow = lookup.dr_abs_diff_pow_q[y_coord](d, r);
                const auto abs_z_diff_pow = lookup.dr_abs_diff_pow_q[z_coord](d, r);
                const auto zij_coeff_on_y = lookup.dr_zij_coeffs[y_coord](d, r);
                const auto zij_coeff_on_z = lookup.dr_zij_coeffs[z_coord](d, r);
                const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                coh(num_reg + d, r) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }

        for (int64 d1 = 0; d1 < num_dis; ++d1) {
            const int64 g1 = num_reg + d1;
            for (int64 d2 = d1 + 1; d2 < num_dis; ++d2) {
                const int64 g2 = num_reg + d2;
                const auto abs_y_diff_pow = lookup.dd_abs_diff_pow_q[y_coord](d2, d1);
                const auto abs_z_diff_pow = lookup.dd_abs_diff_pow_q[z_coord](d2, d1);
                const auto zij_coeff_on_y = lookup.dd_zij_coeffs[y_coord](d2, d1);
                const auto zij_coeff_on_z = lookup.dd_zij_coeffs[z_coord](d2, d1);
                const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                coh(g2, g1) = (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
        }
    }


    inline void build_coh_matrix(const real_t f, const CompCohCoeffs &comp_coh_coeffs, const CohLookup& lookup, MatrixXr &buffer, MatrixXr &coh) {
        switch (comp_coh_coeffs.coh_type) {
            case CohModel::iec: {
                const real_t decay_rate = cal_decay_rate(f, comp_coh_coeffs);
                build_iec_coh_buffer(decay_rate, lookup, buffer);
                build_iec_coh_matrix(decay_rate, lookup, buffer, coh);
                break;
            }
            case CohModel::general: {
                const real_t decay_rate = cal_decay_rate(f, comp_coh_coeffs);
                build_general_coh_matrix(decay_rate, lookup, coh);
                break;
            }
            case CohModel::api: {
                build_api_coh_matrix(f, comp_coh_coeffs.u10, lookup, coh);
                break;
            }
            case CohModel::none: {
                break;
            }
        }
    }
}

#endif // VENTUSGEN_PROCESS_COHERENCE_COH_MATRIX_BUILDER_H
