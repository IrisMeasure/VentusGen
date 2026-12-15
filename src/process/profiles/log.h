//
// Defines the logarithmic wind speed profile (LogProfile) for TurbSim.

#ifndef VENTUSGEN_PROCESS_PROFILES_LOG_H
#define VENTUSGEN_PROCESS_PROFILES_LOG_H

#include <Eigen/Dense>

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/utils.h"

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
}

#endif // VENTUSGEN_PROCESS_PROFILES_LOG_H
