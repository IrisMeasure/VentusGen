//
// IEC wind field conditioning specifications.
// Provides point sigma calculation and IEC scaling for wind time series.

#ifndef VENTUSGEN_PROCESS_SCALING_IEC_SPECS_H
#define VENTUSGEN_PROCESS_SCALING_IEC_SPECS_H

#include <array>
#include <Eigen/Dense>

#include "../../core/constants.h"
#include "../grid/grid_topology.h"

namespace ventusgen::conditioning {
    inline VectorXr cal_point_sigma(const MatrixXr &vel_ts_block, const int64 n_times) {
        const double n_times_inv = 1.0 / static_cast<double>(n_times);

        if constexpr (std::is_same_v<real_t, double>) {
            const auto v_sum = vel_ts_block.colwise().sum();
            const auto v_sq_sum = vel_ts_block.colwise().squaredNorm();
            const auto v_mean = v_sum * n_times_inv;
            const auto v_sq_mean = v_sq_sum * n_times_inv;
            return (v_sq_mean - v_mean.cwiseSquare()).cwiseMax(0.0).cwiseSqrt();
        } else {
            const int64 n_dof = vel_ts_block.cols();
            VectorXr point_sigma(n_dof);
            Eigen::VectorXd col_double(n_times);
            for (int64 i_dof = 0; i_dof < n_dof; ++i_dof) {
                col_double = vel_ts_block.col(i_dof).cast<double>();
                const double v_sum = col_double.sum();
                const double v_sq_sum = col_double.squaredNorm();
                const double v_mean = v_sum * n_times_inv;
                const double v_sq_mean = v_sq_sum * n_times_inv;
                const double variance = std::max(v_sq_mean - v_mean * v_mean, 0.0);
                point_sigma(i_dof) = static_cast<real_t>(std::sqrt(variance));
            }
            return point_sigma;
        }
    }

    inline Status scaling_iec(const int64 scale_mode, const grid::GridTopology &grid,
                            const std::array<real_t, wind_comps> sigma_iec,
                            const std::array<CohModel, wind_comps> coh_types, MatrixXr &vel_ts) {
        if (scale_mode == 0) { return {}; }
        const int64 hub_idx = grid.get_hub_global_idx();
        const int64 scale_idx = hub_idx >= 0 ? hub_idx : 0;

        const int64 n_points = grid.get_num_points(PointType::all);
        const int64 n_times = vel_ts.rows();

        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            if (scale_mode == 1 || coh_types[i_comp] == CohModel::none) {
                const auto scale_point_sigma = cal_point_sigma(vel_ts.middleCols(n_points * i_comp + scale_idx, 1), n_times);
                const auto scale_factor = sigma_iec[i_comp] / scale_point_sigma(0);
                vel_ts.middleCols(n_points * i_comp, n_points) *= scale_factor;
            } else {
                const auto point_sigmas = cal_point_sigma(vel_ts.middleCols(n_points * i_comp, n_points), n_times);
                const auto point_factors = sigma_iec[i_comp] * point_sigmas.cwiseInverse();
                vel_ts.middleCols(n_points * i_comp, n_points) *= point_factors.asDiagonal();
            }
        }

        if (scale_mode == 1 && scale_idx != hub_idx) {
            return {.sev = Severity::coercion,
                .msg = "It is required to use the hub point for post‑processing scaling of the wind field, "
                         "i.e., [ScaleIEC] == 1. However, the hub point is not the scaling reference here; "
                         "the scaling is actually performed using the grid point with index 0. This is statistically equivalent."};
        }

        return {};
    }
}

#endif // VENTUSGEN_PROCESS_SCALING_IEC_SPECS_H
