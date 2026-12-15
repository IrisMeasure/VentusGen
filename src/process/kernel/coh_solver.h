// Per-frequency factorization of the coherence matrix for the CPSD path.
//
// Three strategies, decided from the matrix itself (never from timings, so the
// result is reproducible):
//
//   Identity : every off-diagonal entry is a hard zero -> out = z (O(n)).
//   Sparse   : lower-triangle density below `density`   -> SimplicialLLT (O(nnz)).
//   Dense    : everything else                          -> in-place LLT (O(n^3)).
//
// Identity is analytic and independent of the sparse policy. The build zeroes an
// entry when its exponent is below `exp_tol`; for the separable models
//
//     exponent = -a*sqrt(f^2/u_hub^2 + b^2) * K_ij
//
// so "all off-diagonals are zero" is a closed-form threshold on f, computed once
// per component from `K_min = min_ij K_ij` (IEC: distance, GENERAL: dist_pow *
// zm_pow). It applies in every mode, skips both the build and the factorization,
// and does not depend on SparseTol/SparseDensity.
//
// API is not separable (its exponent mixes f^0.92 and f^0.85), so it gets a
// conservative threshold instead of that closed form: the pair norm of (Ay, Az)
// is smallest for one pair, that norm lower-bounds every pair's norm at any f,
// and the f* this bound yields can only fire too late, never too early.
//
// The sparse strategy does not build the n x n matrix. `make_sparse_plan` counts
// the kept lower-triangle entries with the builder's own zeroing rule and the
// same `|value| > SparseTol` test, and `append_sparse_triplets` emits exactly
// those entries. Both share the value function in `coh_sparse_plan.h`, so a
// frequency that passes the density test produces exactly `plan.nnz` triplets.
// The dense build runs only when the plan rejects the frequency, and again when
// the sparse factorization fails (dropping entries can break positive
// definiteness for a positive tolerance).

#ifndef VENTUSGEN_PROCESS_KERNEL_COH_SOLVER_H
#define VENTUSGEN_PROCESS_KERNEL_COH_SOLVER_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <vector>

#include <Eigen/Dense>
#include <Eigen/Sparse>
#include <Eigen/SparseCholesky>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../result/result.h"
#include "../coherence/coh_lookup.h"
#include "../coherence/coh_matrix_builder.h"
#include "../coherence/coh_sparse_plan.h"

namespace ventusgen::cpsd {

    // Policy for the LLT family only. CE (if it ever lands) gets its own type;
    // it does not consume a coherence matrix, so it must not be squeezed in here.
    struct LltPolicy
    {
        bool sparse = false;      // ExtendedMethod == "SparseLLT"
        real_t tol = 0;           // SparseTol: entries with |coh| <= tol are dropped
        real_t density = 0.05_r;  // SparseDensity: lower-triangle nnz ratio threshold
    };

    // Dense path: keeps the exact expressions of 0.1.0 so that
    // ExtendedMethod = "none" stays bit-identical.
    class DenseFactorizer
    {
    public:
        explicit DenseFactorizer(MatrixXr& coh_matrix) : coh(coh_matrix), llt(coh_matrix) {}

        // Returns false when the matrix is not positive definite.
        bool apply(const VectorXcr& z, Eigen::Ref<VectorXcr> out)
        {
            llt.compute(coh);
            if (llt.info() != Eigen::Success) { return false; }

            out.noalias() = coh.triangularView<Eigen::Lower>() * z;
            return true;
        }

    private:
        MatrixXr& coh;
        Eigen::LLT<Eigen::Ref<MatrixXr>> llt;
    };

    // Sparse path: factorizes the triplets produced by the plan. The dense matrix
    // stays untouched, so the dense factorizer can still use it if this fails.
    class SparseFactorizer
    {
    public:
        explicit SparseFactorizer(const int64 points) : n(points) {}

        // Returns false when the matrix is not positive definite.
        bool solve(const std::vector<Eigen::Triplet<real_t>>& triplets, const VectorXcr& z,
                   Eigen::Ref<VectorXcr> out)
        {
            matrix.resize(static_cast<int>(n), static_cast<int>(n));

            matrix.setFromTriplets(triplets.begin(), triplets.end());

            llt.compute(matrix);
            if (llt.info() != Eigen::Success) { return false; }

            // NaturalOrdering: P == I, so the dense factor is L itself.
            // Switching to AMDOrdering would require P^T * (L * z) here.
            out = llt.matrixL() * z;
            return true;
        }

    private:
        int64 n;
        Eigen::SparseMatrix<real_t> matrix;
        Eigen::SimplicialLLT<Eigen::SparseMatrix<real_t>, Eigen::Lower, Eigen::NaturalOrdering<int>> llt;
    };

    class CohSolver
    {
    public:
        CohSolver(const int64 points, const int64 grid_ny, const int64 grid_nz, LltPolicy llt_policy)
            : n_points(points), policy(llt_policy), coh(points, points), rr(grid_ny, grid_nz), dense(coh)
        {
            if (policy.sparse) { sparse = std::make_unique<SparseFactorizer>(points); }
        }

        CohSolver(const CohSolver&) = delete;
        CohSolver& operator=(const CohSolver&) = delete;
        CohSolver(CohSolver&&) = delete;
        CohSolver& operator=(CohSolver&&) = delete;

        // Builds the coherence matrix for `f` and applies one factor of it to `z`.
        [[nodiscard]] Status solve(const CompCohCoeffs& coeffs, const CohLookup& lookup, const real_t f,
                                   const VectorXcr& z, Eigen::Ref<VectorXcr> out)
        {
            // Identity: the whole matrix is exactly I, so L == I and out == z.
            // This is a property of the coherence function alone, so it applies
            // in every mode and skips the build as well.
            if (!identity_prepared) { prepare_identity(coeffs, lookup); }
            if (!identity_impossible && static_cast<double>(f) > identity_freq) {
                out = z;
                return {};
            }

            if (policy.sparse && n_points >= min_points_for_sparse) {
                make_sparse_plan(f, coeffs, lookup, policy.tol, rr, plan);
                if (sparse_worth_it(plan.nnz)) {
                    triplets.clear();
                    triplets.reserve(static_cast<std::size_t>(plan.nnz));
                    append_sparse_triplets(f, coeffs, lookup, policy.tol, rr, plan, triplets);
                    if (sparse->solve(triplets, z, out)) {
                        return {};
                    }
                    // Not positive definite: fall through to the dense path. With
                    // SparseTol == 0 both matrices are identical, so this is only
                    // reachable for a positive tolerance, where dropping entries can
                    // break positive definiteness.
                }
            }

            build_coh_matrix(f, coeffs, lookup, rr, coh);

            if (!dense.apply(z, out)) {
                return {
                    Severity::fatal, fmt::format(
                        "The coherence matrix for the {}-component at frequency {:.4f} Hz is not positive definite. Cholesky Decomposition failed.",
                        comp_char[coeffs.wind_comp], f)
                };
            }
            return {};
        }

    private:
        // Closed-form threshold f* such that every off-diagonal exponent is a
        // hard zero for f > f*. If no such f exists, `identity_impossible` is set.
        // Computed once per component; O(n) for IEC, O(n^2) for GENERAL and API.
        void prepare_identity(const CompCohCoeffs& coeffs, const CohLookup& lookup)
        {
            identity_prepared = true;

            // 1% margin: the build zeroes on a strict "< exp_tol", so require a
            // clear margin instead of sitting on the boundary.
            constexpr auto exponent_limit = -static_cast<double>(exp_tol) * 1.01;

            if (coeffs.coh_type == CohModel::none) {
                identity_impossible = true;
                return;
            }

            // API: exponent = -sqrt((f^0.92 * Ay)^2 + (f^0.85 * Az)^2) / u10, so an
            // entry is a hard zero once that root passes exponent_limit * u10.
            // Below 1 Hz the bound is f^0.92 * norm, above it f^0.85 * norm, so the
            // exponent has to match the side of 1 Hz the threshold lands on; taking
            // the other one would fire too early.
            if (coeffs.coh_type == CohModel::api) {
                const auto u10 = static_cast<double>(coeffs.u10);
                const auto norm = static_cast<double>(min_api_factor(lookup));
                if (!(u10 > 0.0) || !(norm > 0.0)) {
                    identity_impossible = true;
                    return;
                }
                const double c = exponent_limit * u10 / norm;
                identity_freq = (c >= 1.0) ? std::pow(c, 1.0 / 0.85) : std::pow(c, 1.0 / 0.92);
                return;
            }

            const auto a = static_cast<double>(coeffs.decrement);
            const auto b = static_cast<double>(coeffs.offset);
            const auto u = static_cast<double>(coeffs.u_hub);

            if (!(a > 0.0) || !(u > 0.0)) {
                identity_impossible = true;
                return;
            }

            const double k_min = (coeffs.coh_type == CohModel::iec)
                ? static_cast<double>(min_iec_factor(lookup))
                : static_cast<double>(min_general_factor(lookup));

            if (!(k_min > 0.0)) {
                identity_impossible = true;
                return;
            }

            // a * sqrt(f^2/u^2 + b^2) * k_min > exponent_limit
            const double s = exponent_limit / (a * k_min);
            if (s <= std::abs(b)) {
                identity_freq = 0.0;  // identity at every frequency
                return;
            }
            identity_freq = u * std::sqrt(s * s - b * b);
        }

        // IEC: exponent = -a*sqrt(...) * distance, so K_min is the shortest
        // off-diagonal distance. rr_dist is monotone in both offsets, so the
        // regular part is the smaller of the two first neighbours; discrete
        // pairs still need their (small) scans.
        static real_t min_iec_factor(const CohLookup& lookup)
        {
            real_t k = std::numeric_limits<real_t>::max();

            if (lookup.num_y > 1) { k = std::min(k, lookup.rr_dist(1, 0)); }
            if (lookup.num_z > 1) { k = std::min(k, lookup.rr_dist(0, 1)); }
            for (int64 r = 0; r < lookup.num_reg; ++r) {
                for (int64 d = 0; d < lookup.num_dis; ++d) { k = std::min(k, lookup.dr_dist(d, r)); }
            }
            for (int64 d2 = 0; d2 < lookup.num_dis; ++d2) {
                for (int64 d1 = d2 + 1; d1 < lookup.num_dis; ++d1) { k = std::min(k, lookup.dd_dist(d1, d2)); }
            }
            return k;
        }

        // GENERAL: exponent = -a*sqrt(...) * dist_pow * zm_pow, so K_min is the
        // smallest dist_pow * zm_pow over off-diagonal pairs. dist_pow is
        // r^(1+CohExp) with CohExp >= 0 (validated), hence monotone in the
        // separation: for a fixed height pair the closest feasible pair is
        // d_iy = 0 (or 1 when d_iz = 0). That removes the n^2 scan.
        static real_t min_general_factor(const CohLookup& lookup)
        {
            real_t k = std::numeric_limits<real_t>::max();

            for (int64 iz1 = 0; iz1 < lookup.num_z; ++iz1) {
                for (int64 iz2 = iz1; iz2 < lookup.num_z; ++iz2) {
                    const int64 d_iz = iz2 - iz1;
                    const real_t zm = lookup.rr_zm_pow(iz1 + iz2);
                    if (d_iz == 0) {
                        if (lookup.num_y > 1) {
                            k = std::min(k, lookup.rr_dist_pow(1, 0) * zm);  // skip the diagonal pair
                        }
                    }
                    else {
                        k = std::min(k, lookup.rr_dist_pow(0, d_iz) * zm);
                    }
                }
            }
            for (int64 d = 0; d < lookup.num_dis; ++d) {
                for (int64 r = 0; r < lookup.num_reg; ++r) {
                    k = std::min(k, lookup.dr_dist_pow(d, r) * lookup.dr_zm_pow(d, r));
                }
            }
            for (int64 d2 = 0; d2 < lookup.num_dis; ++d2) {
                for (int64 d1 = d2 + 1; d1 < lookup.num_dis; ++d1) {
                    k = std::min(k, lookup.dd_dist_pow(d1, d2) * lookup.dd_zm_pow(d1, d2));
                }
            }
            return k;
        }

        // API: exponent = -sqrt((f^0.92*Ay)^2 + (f^0.85*Az)^2) / u10, where Ay and
        // Az are the pair's f-independent factors. Both terms grow with f, so the
        // pair with the smallest root of Ay^2 + Az^2 lower-bounds the exponent of
        // every pair at every frequency: f^0.92 * that root below 1 Hz and
        // f^0.85 * it above. This is the one place that still needs the n^2 scan;
        // the IEC and GENERAL factors get away with less because those models
        // separate.
        static real_t min_api_factor(const CohLookup& lookup)
        {
            const auto& dy_rr = lookup.rr_abs_diff_pow_q[y_coord];
            const auto& dz_rr = lookup.rr_abs_diff_pow_q[z_coord];
            const auto& cy_rr = lookup.rr_zij_coeffs[y_coord];
            const auto& cz_rr = lookup.rr_zij_coeffs[z_coord];

            real_t best = std::numeric_limits<real_t>::max();
            auto keep = [&best](const real_t ay, const real_t az) {
                best = std::min(best, ay * ay + az * az);
            };

            // Regular-regular: the y offset starts at 1 within a row, because a zero
            // offset there is the diagonal pair, and at 0 once the rows differ.
            for (int64 iz1 = 0; iz1 < lookup.num_z; ++iz1) {
                for (int64 iz2 = iz1; iz2 < lookup.num_z; ++iz2) {
                    const int64 idx = iz1 * lookup.num_z + iz2;
                    const real_t az = dz_rr(iz2 - iz1) * cz_rr(idx);
                    const real_t ay_scale = cy_rr(idx);
                    const int64 first_diy = (iz2 == iz1) ? 1 : 0;
                    for (int64 diy = first_diy; diy < lookup.num_y; ++diy) {
                        keep(dy_rr(diy) * ay_scale, az);
                    }
                }
            }

            for (int64 d = 0; d < lookup.num_dis; ++d) {
                for (int64 r = 0; r < lookup.num_reg; ++r) {
                    keep(lookup.dr_abs_diff_pow_q[y_coord](d, r) * lookup.dr_zij_coeffs[y_coord](d, r),
                         lookup.dr_abs_diff_pow_q[z_coord](d, r) * lookup.dr_zij_coeffs[z_coord](d, r));
                }
            }

            for (int64 d2 = 0; d2 < lookup.num_dis; ++d2) {
                for (int64 d1 = d2 + 1; d1 < lookup.num_dis; ++d1) {
                    keep(lookup.dd_abs_diff_pow_q[y_coord](d2, d1) * lookup.dd_zij_coeffs[y_coord](d2, d1),
                         lookup.dd_abs_diff_pow_q[z_coord](d2, d1) * lookup.dd_zij_coeffs[z_coord](d2, d1));
                }
            }

            return std::sqrt(best);
        }

        // Compare against n(n+1)/2 in double: n^2 can exceed float's exact range.
        [[nodiscard]] bool sparse_worth_it(const int64 nnz) const
        {
            const double total = 0.5 * static_cast<double>(n_points) * static_cast<double>(n_points + 1);
            return static_cast<double>(nnz) < static_cast<double>(policy.density) * total;
        }

        int64 n_points;
        LltPolicy policy;
        MatrixXr coh;   // declared before `dense`: its LLT binds to this member
        MatrixXr rr;
        DenseFactorizer dense;
        std::unique_ptr<SparseFactorizer> sparse;  // only allocated in sparse mode
        SparsePlan plan;
        std::vector<Eigen::Triplet<real_t>> triplets;
        double identity_freq = 0.0;       // identity for f > this value
        bool identity_prepared = false;
        bool identity_impossible = false;
        static constexpr int64 min_points_for_sparse = 256;
    };

}

#endif // VENTUSGEN_PROCESS_KERNEL_COH_SOLVER_H
