// Per-frequency plan for the sparse lower-triangle factorization.
//
// The dense builder writes an entry only when its exponent is not a hard zero,
// and the sparse factorizer drops entries whose magnitude is <= SparseTol. Both
// tests are reproduced here with the same expressions, types, table reads and
// zeroing rule as the builder, so the count and the enumerated triplets describe
// exactly the kept lower-triangle entries of the matrix the dense path builds.
//
// For a fixed height pair the kept set is a prefix in the y offset: the entry
// magnitude falls with the separation, so the plan stores one integer, the
// largest kept |d_iy|. The dense build is then replaced by
//
//     nnz  : a weighted sum over height pairs (int64) plus the discrete blocks,
//     fill : one pass over the kept offsets of each height pair.
//
// The diagonal is 1 on every point and is always kept: it is counted once per
// regular plane pair and once per discrete point, and emitted with value 1.
//
// The value function is shared by the count and the fill, so a frequency that
// passes the density test yields exactly `plan.nnz` triplets.

#ifndef VENTUSGEN_PROCESS_COHERENCE_COH_SPARSE_PLAN_H
#define VENTUSGEN_PROCESS_COHERENCE_COH_SPARSE_PLAN_H

#include <cassert>
#include <cmath>
#include <cstddef>
#include <vector>

#include <Eigen/Core>
#include <Eigen/Sparse>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "base.h"
#include "coh_lookup.h"
#include "coh_matrix_builder.h"

namespace ventusgen::cpsd {

    // One frequency's entry values. The regular-regular value is a table read for
    // IEC (the builder's buffer, filled by fill_iec_buffer) and is recomputed for
    // GENERAL and API with the builder's expressions.
    struct SparseEntryValues
    {
        CohModel model;
        const CohLookup& lookup;
        real_t decay_rate = 0;   // cal_decay_rate, IEC and GENERAL
        real_t fy = 0;           // f^0.92, API
        real_t fz = 0;           // f^0.85, API
        real_t u10 = 0;          // API

        SparseEntryValues(const real_t f, const CompCohCoeffs& coeffs, const CohLookup& lookup)
            : model(coeffs.coh_type), lookup(lookup)
        {
            switch (model) {
            case CohModel::iec:
            case CohModel::general:
                decay_rate = cal_decay_rate(f, coeffs);
                break;
            case CohModel::api:
                fy = std::pow(f, 0.92_r);
                fz = std::pow(f, 0.85_r);
                u10 = coeffs.u10;
                break;
            default:
                break;
            }
        }

        // IEC only: the buffer is the builder's offset table for this frequency.
        void fill_iec_buffer(MatrixXr& buffer) const
        {
            if (model == CohModel::iec) { build_iec_coh_buffer(decay_rate, lookup, buffer); }
        }

        // One regular-regular entry. `buffer` is the IEC coherence buffer;
        // `iz_sum` = iz1 + iz2 and `zij_idx` = iz1*num_z + iz2 index the GENERAL
        // and API height-pair tables.
        [[nodiscard]] real_t rr(const MatrixXr& buffer, const int64 d_iy, const int64 d_iz,
                                const int64 iz_sum, const int64 zij_idx) const
        {
            switch (model) {
            case CohModel::iec:
                return buffer(d_iy, d_iz);
            case CohModel::general: {
                const real_t dist_pow = lookup.rr_dist_pow(d_iy, d_iz);
                const real_t zm_pow = lookup.rr_zm_pow(iz_sum);
                const real_t exponent = decay_rate * dist_pow * zm_pow;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            case CohModel::api: {
                const auto abs_y_diff_pow = lookup.rr_abs_diff_pow_q[y_coord](d_iy);
                const auto abs_z_diff_pow = lookup.rr_abs_diff_pow_q[z_coord](d_iz);
                const auto zij_coeff_on_y = lookup.rr_zij_coeffs[y_coord](zij_idx);
                const auto zij_coeff_on_z = lookup.rr_zij_coeffs[z_coord](zij_idx);
                const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            default:
                return 0.0_r;
            }
        }

        // Discrete point at `d` against regular point `r`.
        [[nodiscard]] real_t dr(const int64 d, const int64 r) const
        {
            switch (model) {
            case CohModel::iec: {
                const real_t exponent = decay_rate * lookup.dr_dist(d, r);
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            case CohModel::general: {
                const real_t dist_pow = lookup.dr_dist_pow(d, r);
                const real_t zm_pow = lookup.dr_zm_pow(d, r);
                const real_t exponent = decay_rate * dist_pow * zm_pow;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            case CohModel::api: {
                const auto abs_y_diff_pow = lookup.dr_abs_diff_pow_q[y_coord](d, r);
                const auto abs_z_diff_pow = lookup.dr_abs_diff_pow_q[z_coord](d, r);
                const auto zij_coeff_on_y = lookup.dr_zij_coeffs[y_coord](d, r);
                const auto zij_coeff_on_z = lookup.dr_zij_coeffs[z_coord](d, r);
                const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            default:
                return 0.0_r;
            }
        }

        // Discrete point `d2` against discrete point `d1`, d1 < d2.
        [[nodiscard]] real_t dd(const int64 d2, const int64 d1) const
        {
            switch (model) {
            case CohModel::iec: {
                const real_t exponent = decay_rate * lookup.dd_dist(d2, d1);
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            case CohModel::general: {
                const real_t dist_pow = lookup.dd_dist_pow(d2, d1);
                const real_t zm_pow = lookup.dd_zm_pow(d2, d1);
                const real_t exponent = decay_rate * dist_pow * zm_pow;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            case CohModel::api: {
                const auto abs_y_diff_pow = lookup.dd_abs_diff_pow_q[y_coord](d2, d1);
                const auto abs_z_diff_pow = lookup.dd_abs_diff_pow_q[z_coord](d2, d1);
                const auto zij_coeff_on_y = lookup.dd_zij_coeffs[y_coord](d2, d1);
                const auto zij_coeff_on_z = lookup.dd_zij_coeffs[z_coord](d2, d1);
                const auto ay = fy * abs_y_diff_pow * zij_coeff_on_y;
                const auto az = fz * abs_z_diff_pow * zij_coeff_on_z;
                const auto exponent = -std::sqrt(ay * ay + az * az) / u10;
                return (exponent < exp_tol) ? 0.0_r : std::exp(exponent);
            }
            default:
                return 0.0_r;
            }
        }
    };

    struct SparsePlan
    {
        // Lower-triangle entries the sparse factorizer keeps, diagonal included.
        int64 nnz = 0;
        // Largest kept |d_iy| for every height pair, indexed iz1*num_z + iz2
        // (iz2 >= iz1); -1 when that height pair keeps no regular offset.
        std::vector<int32> m;
    };

    // Lower-triangle entries of one height pair, diagonal plane included for
    // d_iz == 0: the `ny` pairs at d_iy == 0 are the diagonal there, and each
    // d_iy > 0 occurs once per plane row or twice between different rows.
    [[nodiscard]] inline int64 regular_pair_count(const int64 ny, const int64 d_iz, const int64 m)
    {
        if (m < 0) { return 0; }
        const int64 prefix = m * ny - m * (m + 1) / 2;
        return (d_iz == 0) ? ny + prefix : ny + 2 * prefix;
    }

    // Counts the kept lower-triangle entries of one frequency without building
    // the matrix. `rr_buffer` is resized and filled for IEC.
    inline void make_sparse_plan(const real_t f, const CompCohCoeffs& coeffs, const CohLookup& lookup,
                                 const real_t tol, MatrixXr& rr_buffer, SparsePlan& plan)
    {
        const SparseEntryValues values(f, coeffs, lookup);
        const int64 ny = lookup.num_y;
        const int64 nz = lookup.num_z;
        const int64 num_reg = lookup.num_reg;
        const int64 num_dis = lookup.num_dis;

        // The builder walks the regular block as num_z planes of num_y points.
        assert(num_reg == ny * nz);

        plan.m.assign(static_cast<std::size_t>(nz * nz), -1);
        // The regular diagonal is part of the d_iz == 0 weights below; only the
        // discrete diagonal is counted here.
        plan.nnz = num_dis;

        values.fill_iec_buffer(rr_buffer);

        for (int64 iz1 = 0; iz1 < nz; ++iz1) {
            for (int64 iz2 = iz1; iz2 < nz; ++iz2) {
                const int64 d_iz = iz2 - iz1;
                const int64 iz_sum = iz1 + iz2;
                const int64 zij_idx = iz1 * nz + iz2;

                int64 m = -1;
                for (int64 d_iy = 0; d_iy < ny; ++d_iy) {
                    const real_t value = values.rr(rr_buffer, d_iy, d_iz, iz_sum, zij_idx);
                    // (0, 0) is the matrix diagonal: kept whatever the tolerance.
                    const bool keep = (d_iy == 0 && d_iz == 0) || (std::abs(value) > tol);
                    if (!keep) { break; }
                    m = d_iy;
                }

#ifndef NDEBUG
                // The scan stops at the first rejected offset. The next two must be
                // rejected as well, otherwise the kept set is not a prefix and the
                // count below misses entries.
                for (int64 probe = m + 1; probe <= m + 2 && probe < ny; ++probe) {
                    const real_t value = values.rr(rr_buffer, probe, d_iz, iz_sum, zij_idx);
                    assert(!(std::abs(value) > tol) && "coherence keep set is not a prefix");
                }
#endif

                plan.m[static_cast<std::size_t>(zij_idx)] = static_cast<int32>(m);
                plan.nnz += regular_pair_count(ny, d_iz, m);
            }
        }

        // Discrete blocks are few: one predicate per pair, no prefix.
        for (int64 d = 0; d < num_dis; ++d) {
            for (int64 r = 0; r < num_reg; ++r) {
                if (std::abs(values.dr(d, r)) > tol) { ++plan.nnz; }
            }
            for (int64 d2 = d + 1; d2 < num_dis; ++d2) {
                if (std::abs(values.dd(d2, d)) > tol) { ++plan.nnz; }
            }
        }
    }

    // Appends the kept lower-triangle entries of one frequency, in the point
    // order iz*num_y + iy followed by the discrete points. Triplet order is
    // irrelevant to setFromTriplets and no entry is emitted twice.
    inline void append_sparse_triplets(const real_t f, const CompCohCoeffs& coeffs, const CohLookup& lookup,
                                       const real_t tol, const MatrixXr& rr_buffer, const SparsePlan& plan,
                                       std::vector<Eigen::Triplet<real_t>>& triplets)
    {
        const SparseEntryValues values(f, coeffs, lookup);
        const int64 ny = lookup.num_y;
        const int64 nz = lookup.num_z;
        const int64 num_reg = lookup.num_reg;
        const int64 num_dis = lookup.num_dis;

        for (int64 p = 0; p < num_reg + num_dis; ++p) {
            triplets.emplace_back(static_cast<int>(p), static_cast<int>(p), 1.0_r);
        }

        for (int64 iz1 = 0; iz1 < nz; ++iz1) {
            const int64 base1 = iz1 * ny;
            for (int64 iz2 = iz1; iz2 < nz; ++iz2) {
                const int64 d_iz = iz2 - iz1;
                const int64 iz_sum = iz1 + iz2;
                const int64 zij_idx = iz1 * nz + iz2;
                const int64 m = plan.m[static_cast<std::size_t>(zij_idx)];
                if (m < 0) { continue; }
                const int64 base2 = iz2 * ny;

                if (d_iz == 0) {
                    // d_iy == 0 is the diagonal, emitted above.
                    for (int64 d_iy = 1; d_iy <= m; ++d_iy) {
                        const real_t value = values.rr(rr_buffer, d_iy, d_iz, iz_sum, zij_idx);
                        if (std::abs(value) <= tol) { continue; }
                        for (int64 iy = 0; iy + d_iy < ny; ++iy) {
                            triplets.emplace_back(static_cast<int>(base1 + iy + d_iy),
                                                  static_cast<int>(base1 + iy), value);
                        }
                    }
                }
                else {
                    for (int64 d_iy = 0; d_iy <= m; ++d_iy) {
                        const real_t value = values.rr(rr_buffer, d_iy, d_iz, iz_sum, zij_idx);
                        if (std::abs(value) <= tol) { continue; }
                        if (d_iy == 0) {
                            for (int64 iy = 0; iy < ny; ++iy) {
                                triplets.emplace_back(static_cast<int>(base2 + iy),
                                                      static_cast<int>(base1 + iy), value);
                            }
                        }
                        else {
                            for (int64 iy = 0; iy + d_iy < ny; ++iy) {
                                triplets.emplace_back(static_cast<int>(base2 + iy + d_iy),
                                                      static_cast<int>(base1 + iy), value);
                                triplets.emplace_back(static_cast<int>(base2 + iy),
                                                      static_cast<int>(base1 + iy + d_iy), value);
                            }
                        }
                    }
                }
            }
        }

        for (int64 d = 0; d < num_dis; ++d) {
            const int64 row = num_reg + d;
            for (int64 r = 0; r < num_reg; ++r) {
                const real_t value = values.dr(d, r);
                if (std::abs(value) > tol) {
                    triplets.emplace_back(static_cast<int>(row), static_cast<int>(r), value);
                }
            }
            for (int64 d2 = d + 1; d2 < num_dis; ++d2) {
                const real_t value = values.dd(d2, d);
                if (std::abs(value) > tol) {
                    triplets.emplace_back(static_cast<int>(num_reg + d2), static_cast<int>(row), value);
                }
            }
        }
    }

}

#endif // VENTUSGEN_PROCESS_COHERENCE_COH_SPARSE_PLAN_H
