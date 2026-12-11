//
// Defines the logarithmic wind speed profile (LogProfile) and make_log_profile for TurbSim.

#ifndef VENTUSGEN_PROCESS_PROFILES_LOG_H
#define VENTUSGEN_PROCESS_PROFILES_LOG_H

#include <Eigen/Dense>

#include "base.h"
#include "../common.h"
#include "../spec_related.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::profile {

    struct LogProfile: Profile {
        real_t z0 {};
        real_t psi_m {};
        real_t denom {};

        LogProfile(const real_t z_ref, const real_t u_ref,
            const real_t h_flow_ang, const real_t v_flow_ang, const real_t z0, const real_t psi_m):
        Profile(ProfileModel::log, z_ref, u_ref, h_flow_ang, v_flow_ang), z0(z0), psi_m(psi_m), denom(std::log(z_ref / z0) - psi_m) {
        }
        
        LogProfile(LogProfile&&) = default;
        LogProfile& operator=(LogProfile&&) = default;
        LogProfile(const LogProfile&) = delete;
        LogProfile& operator=(const LogProfile&) = delete;
        ~LogProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override {
            if (z <= 0.0_r || denom <= 0.0_r) {
                return 0.0_r;
            }
            const real_t numerator = std::log(z / z0) - psi_m;

            if (numerator <= 0.0_r) {
                return 0.0_r;
            }
            return u_ref * numerator / denom;
        }

        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override {
            if (denom <= 0.0_r) {
                return VectorXr::Zero(z.size());
            }
            const ArrayXr temp = u_ref * ((z.array().cwiseMax(runtime::normal_min) / z0).log() - psi_m) / denom;
            return ((z.array() <= 0.0_r) || (temp < 0.0_r)).select(0.0_r, temp).matrix();
        }

        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), h_flow_ang); }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }
    };

    inline LogProfile make_log_profile(const InputParameters &inputs) {
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        const real_t z_ref = utils::as_real(met.ref_ht);
        const real_t u_ref = utils::as_real(met.u_ref);
        const real_t h_flow_ang = utils::as_real(model.h_flow_ang);
        const real_t v_flow_ang = utils::as_real(model.v_flow_ang);

        const auto turb_model = get_turb_model(inputs);

        const real_t orig_rich_no = utils::as_real_opt(non_iec_met.rich_no).value_or(0.0);
        const auto rich_no = process_rich_no(turb_model, orig_rich_no);
        const auto zeta = cal_zeta_stability(turb_model, rich_no);
        const auto psi_m = cal_psi_m(zeta);
        const auto z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(turb_model));

        // todo: This may fail. Consider returning Result<T>
        return {z_ref, u_ref, h_flow_ang, v_flow_ang, z0, psi_m};
    }
}

#endif // VENTUSGEN_PROCESS_PROFILES_LOG_H
