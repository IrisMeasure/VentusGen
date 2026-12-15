//
// Defines Reynolds stress coefficients and the routine that applies them to the
// velocity time series.  The per-model amplitudes and the [PC_UW]/[PC_UV]/[PC_VW]
// overrides are resolved in src/resolver; this header only carries the solved
// values and the field operation.

#ifndef VENTUSGEN_PROCESS_SCALING_REYNOLDS_STRESS_H
#define VENTUSGEN_PROCESS_SCALING_REYNOLDS_STRESS_H

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include <Eigen/Dense>
#include <fmt/format.h>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/enums.h"
#include "../../result/result.h"
#include "../grid/grid_topology.h"

namespace ventusgen::conditioning {
    struct ReynoldsCoeffs {
        real_t pc_uw;
        real_t pc_uv;
        real_t pc_vw;
        bool skip_uw;
        bool skip_uv;
        bool skip_vw;
    };

    inline Status scaling_reynolds_stress(const ReynoldsCoeffs &reynolds_coeffs, const grid::GridTopology &grid,
                                          MatrixXr &vel_ts) {

        if (reynolds_coeffs.skip_vw && reynolds_coeffs.skip_uw && reynolds_coeffs.skip_uv) {
            return {};
        }

        const int64 hub_idx = grid.get_hub_global_idx();
        if (hub_idx < 0) {
            return {.sev = Severity::warning,
                .msg = "The scaling based on Reynolds stress requires the time series at the hub point. "
                "However, the grid topology provides no hub point; "
                "therefore, this scaling cannot be performed."};
        }

        const int64 n_times = vel_ts.rows();
        const int64 n_points = grid.get_num_points(PointType::all);
        const auto pc_vw = reynolds_coeffs.pc_vw, pc_uw = reynolds_coeffs.pc_uw, pc_uv = reynolds_coeffs.pc_uv;

        const Eigen::VectorXd u_hub_ts = vel_ts.middleCols(hub_idx + u_comp * n_points, 1).cast<double>();
        const Eigen::VectorXd v_hub_ts = vel_ts.middleCols(hub_idx + v_comp * n_points, 1).cast<double>();
        const Eigen::VectorXd w_hub_ts = vel_ts.middleCols(hub_idx + w_comp * n_points, 1).cast<double>();

        const auto uw_mean = static_cast<real_t>(u_hub_ts.cwiseProduct(w_hub_ts).mean());
        const auto uv_mean = static_cast<real_t>(u_hub_ts.cwiseProduct(v_hub_ts).mean());
        const auto vw_mean = static_cast<real_t>(v_hub_ts.cwiseProduct(w_hub_ts).mean());
        const auto uu_mean = static_cast<real_t>(u_hub_ts.cwiseSquare().mean());
        const auto ww_mean = static_cast<real_t>(w_hub_ts.cwiseSquare().mean());

        real_t alpha_uw = (pc_uw - uw_mean) / uu_mean;
        const real_t alpha_wv_numer = uu_mean * (pc_vw - vw_mean - alpha_uw * uv_mean) - pc_uw * (pc_uv - uv_mean);
        const real_t alpha_wv_denom = uu_mean * (ww_mean + alpha_uw * uw_mean) - uw_mean * pc_uw;
        real_t alpha_wv = alpha_wv_numer / alpha_wv_denom;
        real_t alpha_uv = (pc_uv - uv_mean - alpha_wv * uw_mean) / uu_mean;

        if (reynolds_coeffs.skip_vw) { alpha_wv = 0.0_r; }
        if (reynolds_coeffs.skip_uw) { alpha_uw = 0.0_r; }
        if (reynolds_coeffs.skip_uv) { alpha_uv = 0.0_r; }

        std::vector<std::string> clamped_comps{};
        auto clamp_alpha = [&clamped_comps](const real_t alpha, const std::string_view comp) {
            if (std::abs(alpha) > 1.0_r) {
                clamped_comps.emplace_back(comp);
                return std::clamp(alpha, -1.0_r, 1.0_r);
            }
            return alpha;
        };

        alpha_uw = clamp_alpha(alpha_uw, "uw");
        alpha_uv = clamp_alpha(alpha_uv, "uv");
        alpha_wv = clamp_alpha(alpha_wv, "vw");

        VectorXr v_new(n_times);
        VectorXr w_new(n_times);
        for (int64 i_point = 0; i_point < n_points; ++i_point) {
            auto u_col = vel_ts.col(u_comp * n_points + i_point);
            auto v_col = vel_ts.col(v_comp * n_points + i_point);
            auto w_col = vel_ts.col(w_comp * n_points + i_point);
            v_new.noalias() = alpha_uv * u_col + v_col + alpha_wv * w_col;
            w_new.noalias() = alpha_uw * u_col + w_col;
            vel_ts.col(v_comp * n_points + i_point) = v_new;
            vel_ts.col(w_comp * n_points + i_point) = w_new;
        }

        if (clamped_comps.empty()) { return {}; }
        return {
            .sev = Severity::warning,
            .msg = fmt::format(
                "Scaling terms of [{}] components exceed 1.0, and they have been clamped into range [-1, 1]. "
                "Reynolds stresses may be affected.", fmt::join(clamped_comps, ", "))
        };
    }
}

#endif // VENTUSGEN_PROCESS_SCALING_REYNOLDS_STRESS_H
