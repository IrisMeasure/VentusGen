// This checks the "best-case" scenario for coherence at the minimum frequency.
// If even the highest possible coherence in the grid is basically zero (below
// our threshold), the matrix is effectively diagonal. In that case, we can skip
// the heavy math entirely and just treat the points as independent random
// variables. A great little optimization to skip dead weight.

#ifndef VENTUSGEN_PROCESS_COHERENCE_DEGENERACY_CHECKER_H
#define VENTUSGEN_PROCESS_COHERENCE_DEGENERACY_CHECKER_H

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../grid/grid_topology.h"

namespace ventusgen::cpsd {
    inline bool check_degeneracy_iec(const real_t min_f, const CompCohCoeffs &coh_coeffs, const grid::GridTopology &grid)
    {
        // Coh_{i,j} = \exp ( -a * d * \sqrt{ (f / u_{hub})^2 + b^2 })
        // For fixed a > 0 and b \in \mathbb{R}, the coherence is a monotonically decreasing
        // function of both frequency f and distance d.
        // Therefore, we only need to evaluate the minimum possible values of f and d
        // to find the maximum possible coherence.
        //
        // If user-defined discrete points exist, the true minimum distance might
        // be smaller than the regular grid resolution. However, this heuristic remains
        // robust enough unless extreme decay parameters are paired with unusually dense
        // user-defined points.

        const real_t a = coh_coeffs.decrement;
        const real_t b = coh_coeffs.offset;
        // Considering the auto generated hub point
        const real_t min_res = 0.5_r * std::min(grid.get_y_res(), grid.get_z_res());
        const real_t u_hub = coh_coeffs.u_hub;
        const real_t control_hypot_v = std::max(b, min_f / u_hub);
        return std::exp(-a * control_hypot_v * min_res) < runtime::normal_min;
    }

    inline bool check_degeneracy_general(const real_t min_f, const CompCohCoeffs &coh_coeffs, const grid::GridTopology &grid)
    {
        // Coh_{i,j} = \exp( -a * (d / zm) ^ coh_exp * d * \sqrt{(f / u)^2 + b^2} )
        // To find the maximum possible coherence (which determines if the matrix is degenerate),
        // we need to minimize the magnitude of the negative exponent term.
        // We evaluate this at the minimum frequency `min_f`.

        const real_t a = coh_coeffs.decrement;
        const real_t b = coh_coeffs.offset;
        const real_t u_hub = coh_coeffs.u_hub;
        const real_t coh_exp = coh_coeffs.coh_exp;
        real_t d;
        real_t zm;
        // The exponent contains the term: (d / zm)^coh_exp * d = d^(coh_exp + 1) * zm^(-coh_exp)
        // We minimize this term by finding the appropriate extremes for d and zm based on coh_exp.

        if (coh_exp >= 0) {
            // For coh_exp >= 0: d^(coh_exp+1) increases with d, and zm^(-coh_exp) decreases with zm.
            // Therefore, we need min(d) and max(zm).
            d = 0.5_r * std::min(grid.get_y_res(), grid.get_z_res());
            zm = grid.get_z_top();
        } else {
            // For coh_exp < 0: zm^(-coh_exp) increases with zm. Thus, we need min(zm).
            zm = runtime::ground_tol;

            // For d, the behavior depends on whether (coh_exp + 1) is positive or negative:
            // 1. If coh_exp < -1, d^(coh_exp+1) decreases with d, so we need max(d).
            // 2. If -1 < coh_exp < 0, d^(coh_exp+1) increases with d, so we need min(d).
            // 3. If coh_exp == -1, d^0 = 1, so d does not affect the result.

            if (coh_exp <= -1.0_r) {
                const auto y_side_length = grid.get_y_side_length();
                const auto z_max = grid.get_z_top();
                d = std::sqrt(y_side_length * y_side_length + z_max * z_max);
            } else {
                d = 0.5_r * std::min(grid.get_y_res(), grid.get_z_res());
            }
        }
        // Conservative lower bound for the sqrt term, avoiding unnecessary sqrt computatio
        const real_t control_hypot_v = std::max(b, min_f / u_hub);
        const real_t c = -a * control_hypot_v * d * std::pow(d / zm, coh_exp);

        // If the maximum possible coherence (exp(c)) is still below the threshold,
        // the coherence matrix is effectively diagonal (degenerate).
        return std::exp(c) < runtime::normal_min;
    }

    inline bool check_degeneracy(const real_t min_f, const CompCohCoeffs &coh_coeffs, const grid::GridTopology &grid) {
        switch (coh_coeffs.coh_type) {
            case CohModel::iec: {
                return check_degeneracy_iec(min_f, coh_coeffs, grid);
            }
            case CohModel::general: {
                return check_degeneracy_general(min_f, coh_coeffs, grid);
            }
            case CohModel::api:
            case CohModel::none: { return false; }
        }
        return false;
    }
}

#endif // VENTUSGEN_PROCESS_COHERENCE_DEGENERACY_CHECKER_H
