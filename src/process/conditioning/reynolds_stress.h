//
// Defines Reynolds stress coefficients and scaling routines for conditioning velocity time series.
// Provides ReynoldsCoeffs, get_default_reynolds_coeffs, and scaling_reynolds_stress.

#ifndef VENTUSGEN_PROCESS_SCALING_REYNOLDS_STRESS_H
#define VENTUSGEN_PROCESS_SCALING_REYNOLDS_STRESS_H

#include <Eigen/Dense>

#include "../common.h"
#include "../../core/constants.h"
#include "../../rng/rng.h"
#include "../grid/grid_topology.h"
#include "../grid/velocity_layout.h"

namespace ventusgen::conditioning {
    struct ReynoldsCoeffs {
        real_t pc_uw;
        real_t pc_uv;
        real_t pc_vw;
        bool skip_uw;
        bool skip_uv;
        bool skip_vw;
    };

    inline ReynoldsCoeffs get_default_reynolds_coeffs(const InputParameters &inputs,
                                                      const grid::GridTopology &grid,
                                                      const grid::VelocityLayout &velocity_layout,
                                                      RNG &rng) {
        // Mod: TurbSim shifts the topmost point here, but this conflicts with the grid. Strictly enforce the grid.
        const auto num_z = grid.get_num_z();
        const VectorXr reg_z_velocities = velocity_layout.get_velocity(PointType::regular);
        const real_t height = grid.get_z_side_length();
        const auto shear = (reg_z_velocities(num_z - 1) - reg_z_velocities(0)) / height;

        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;
        const auto turb_model = get_turb_model(inputs);

        real_t rich_no = utils::as_real_opt(non_iec_met.rich_no).value_or(0.0_r);
        rich_no = process_rich_no(turb_model, rich_no);

        const auto z_ref = velocity_layout.z_ref;
        const auto u_ref = velocity_layout.u_ref;
        const auto z_hub = velocity_layout.z_hub;
        const auto u_hub = velocity_layout.u_hub;

        const real_t z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(turb_model));
        const real_t zeta = cal_zeta_stability(turb_model, rich_no);
        const real_t ustar_diab = cal_ustar_diab(u_ref, z_ref, z0, zeta);
        const real_t default_ustar = cal_ustar(turb_model, ustar_diab, zeta);
        const real_t ustar = utils::as_real_opt(non_iec_met.u_star).value_or(default_ustar);

        real_t zeta_ob;
        real_t ustar_ob;

        switch (turb_model) {
            case TurbModel::nwtcup: {
                zeta_ob = std::clamp(zeta, -0.5_r, 3.5_r);
                ustar_ob = std::clamp(ustar, 0.2_r, 1.4_r);
                break;
            }
            default: {
                zeta_ob = zeta;
                ustar_ob = ustar;
                break;
            }
        }

        const real_t ustar_ob_sq = ustar_ob * ustar_ob;
        real_t pc_uw, pc_uv, pc_vw;
        bool skip_uw = false, skip_uv = false, skip_vw = false;

        struct PcCalculationCoeffs {
            real_t c{};
            real_t u_hub_coeff{};
            real_t rich_no_coeff{};
            real_t zeta_coeff{};
            real_t shear_coeff{};
            real_t ustar_coeff{};
        };

        auto cal_pc = [=](const PcCalculationCoeffs& pc_coeffs) {
            return pc_coeffs.c
                   + pc_coeffs.u_hub_coeff * u_hub
                   + pc_coeffs.rich_no_coeff * rich_no
                   + pc_coeffs.zeta_coeff * zeta_ob
                   + pc_coeffs.shear_coeff * shear
                   + pc_coeffs.ustar_coeff * ustar_ob_sq;
        };

        // pc_uw
        real_t random_sign;
        rng.fill_uniform(&random_sign, 1);
        switch (turb_model) {
            case TurbModel::nwtcup: {
                if (z_hub > 47.0_r) { pc_uw = cal_pc({0.165, -0.0232, -0.0129, 0.0, -0.758, 1.337}); } else if (
                    z_hub >= 26.0_r) { pc_uw = cal_pc({0.00279, -0.00139, 0.0, 0.0, 0.179, 1.074}); } else {
                    pc_uw = cal_pc({-0.1310, 0.0239, 0.0, 0.0, 0.0, 0.556});
                }
                pc_uw = std::max(pc_uw, 0.0_r);
                if (pc_uw > 0.0) {
                    const auto sign_prob = 0.765_r + 0.57_r / runtime::pi * std::atan(
                                               0.88356_r * std::log(pc_uw) + 2.47668_r);
                    pc_uw = random_sign <= sign_prob ? -pc_uw : pc_uw;
                }
                break;
            }
            case TurbModel::wf_14d: {
                pc_uw = random_sign > 0.9937 ? ustar_ob_sq : -ustar_ob_sq;
                break;
            }
            case TurbModel::usrinp: {
                pc_uw = 0.0_r;
                skip_uw = true;
                break;
            }
            default: {
                pc_uw = -ustar_ob_sq;
                break;
            }
        }

        // pc_uv
        rng.fill_uniform(&random_sign, 1);
        switch (turb_model) {
            case TurbModel::nwtcup: {
                if (z_hub > 47.0_r) { pc_uv = cal_pc({0.669, -0.0300, -0.0911, 0.0, -1.393, 1.421}); } else if (
                    z_hub >= 26.0_r) { pc_uv = cal_pc({1.521, -0.00635, -0.2200, 0.0, -3.858, 3.214}); } else {
                    pc_uv = cal_pc({0.462, -0.01400, 0.0, 0.0, 0.0, 1.277});
                }
                pc_uv = std::max(pc_uv, 0.0_r);
                if (pc_uv > 0.0) {
                    const auto sign_prob = 0.33_r + 0.64_r / runtime::pi * std::atan(
                                               -0.374775_r * std::log(pc_uv) - 0.205681_r);
                    pc_uv = random_sign <= sign_prob ? -pc_uv : pc_uv;
                }
                break;
            }
            case TurbModel::wf_upw: {
                pc_uv = cal_pc({0.0202, 0.0, 0.0, 0.0, -2.461, 0.890});
                pc_uv = std::max(pc_uv, 0.0_r);
                if (random_sign < 0.7315_r) pc_uv = -pc_uv;
                break;
            }
            case TurbModel::wf_07d: {
                pc_uv = cal_pc({0.5040, 0.0, 0.0, 0.0, 0.0, 0.177});
                pc_uv = std::max(pc_uv, 0.0_r);
                if (random_sign < 0.7355_r) pc_uv = -pc_uv;
                break;
            }
            case TurbModel::wf_14d: {
                pc_uv = cal_pc({0.0430, 0.0, 0.0, 0.0, 0.0, 0.258});
                pc_uv = std::max(pc_uv, 0.0_r);
                if (random_sign < 0.4423_r) pc_uv = -pc_uv;
                break;
            }
            default: {
                pc_uv = 0.0_r;
                skip_uv = true;
                break;
            }
        }

        // pc_vw
        rng.fill_uniform(&random_sign, 1);
        switch (turb_model) {
            case TurbModel::nwtcup: {
                if (z_hub > 47.0_r) {
                    pc_vw = cal_pc({0.174, 0.00154, -0.0270, -0.00741, -1.131, 0.380});
                } else if (z_hub >= 26.0_r) {
                    pc_vw = cal_pc({0.120, 0.00283, -0.0227, 0.0, -0.825, 0.306});
                } else {
                    pc_vw = cal_pc({0.0165, 0.00833, 0.0, 0.0, 0.0, 0.224});
                }
                pc_vw = std::max(pc_vw, 0.0_r);
                if (pc_vw > 0.0) {
                    const auto sign_prob = 0.725_r + 0.65_r / runtime::pi * std::atan(
                                               0.654886_r * std::log(pc_vw) + 1.777198_r);
                    pc_vw = random_sign <= sign_prob ? -pc_vw : pc_vw;
                }
                break;
            }
            case TurbModel::wf_upw: {
                pc_vw = cal_pc({0.0263, 0.0, 0.0, 0.0, -0.684, 0.273});
                pc_vw = std::max(pc_vw, 0.0_r);
                if (random_sign < 0.3139_r) pc_vw = -pc_vw;
                break;
            }
            case TurbModel::wf_07d: {
                pc_vw = cal_pc({0.241, 0.0, 0.0, 0.0, 0.0, 0.118});
                pc_vw = std::max(pc_vw, 0.0_r);
                if (random_sign < 0.0982_r) pc_vw = -pc_vw;
                break;
            }
            case TurbModel::wf_14d: {
                pc_vw = cal_pc({-0.0224, 0.0, 0.0, 0.0, 0.0, 0.159});
                pc_vw = std::max(pc_vw, 0.0_r);
                if (random_sign < 0.8436_r) pc_vw = -pc_vw;
                break;
            }
            default: {
                pc_vw = 0.0_r;
                skip_vw = true;
                break;
            }
        }

        return {
            .pc_uw = pc_uw, .pc_uv = pc_uv, .pc_vw = pc_vw, .skip_uw = skip_uw, .skip_uv = skip_uv, .skip_vw = skip_vw
        };
    }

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
