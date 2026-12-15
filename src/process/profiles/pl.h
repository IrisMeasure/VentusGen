//
// Defines the power-law wind speed profile (PlProfile).

#ifndef VENTUSGEN_PROCESS_PROFILES_PL_H
#define VENTUSGEN_PROCESS_PROFILES_PL_H

#include <Eigen/Dense>
#include <optional>

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/utils.h"

namespace ventusgen::profile {

    struct PlProfile: Profile {
        real_t pl_exp {};

        PlProfile(const real_t z_ref, const real_t u_ref,
            const real_t h_flow_ang, const real_t v_flow_ang, const real_t pl_exp):
            Profile(ProfileModel::pl, z_ref, u_ref, h_flow_ang, v_flow_ang), pl_exp(pl_exp) {
        }
        
        PlProfile(PlProfile&&) = default;
        PlProfile& operator=(PlProfile&&) = default;
        PlProfile(const PlProfile&) = delete;
        PlProfile& operator=(const PlProfile&) = delete;
        ~PlProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override
        {
            if (z <= 0) {
                return 0.0_r;
            }
            return u_ref * std::pow(z / z_ref, pl_exp);
        }

        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override
        {
            const ArrayXr temp = u_ref * (z.array().cwiseMax(0.0_r) / z_ref).pow(pl_exp);
            return (z.array() <= 0.0_r).select(0.0_r, temp).matrix();
        }

        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), h_flow_ang); }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }
    };
}

#endif // VENTUSGEN_PROCESS_PROFILES_PL_H
