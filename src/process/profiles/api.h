//
// Defines the API wind speed profile class and factory function for TurbSim.

#ifndef VENTUSGEN_PROCESS_PROFILES_API_H
#define VENTUSGEN_PROCESS_PROFILES_API_H

#include <Eigen/Dense>

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::profile {
    struct ApiProfile: Profile {
        real_t factor;

        ApiProfile(const real_t z_ref, const real_t u_ref, const real_t h_flow_ang, const real_t v_flow_ang):
        Profile(ProfileModel::api, z_ref, u_ref, h_flow_ang, v_flow_ang),
        factor (0.0573_r * std::sqrt(1.0_r + 0.15_r * u_ref)) {}
        
        ApiProfile(ApiProfile&&) = default;
        ApiProfile& operator=(ApiProfile&&) = default;
        ApiProfile(const ApiProfile&) = delete;
        ApiProfile& operator=(const ApiProfile&) = delete;
        ~ApiProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override {
            return u_ref * (factor * std::log(z / z_ref));
        }

        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override {
            return u_ref * (factor * (z.array() / z_ref).log()).matrix();
        }

        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override  { return VectorXr::Constant(z.size(), h_flow_ang); }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }
    };

    inline ApiProfile make_api_profile(const InputParameters &inputs) {
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;

        const real_t z_ref = utils::as_real(met.ref_ht);
        const real_t u_ref = utils::as_real(met.u_ref);
        const real_t h_flow_ang = utils::as_real(model.h_flow_ang);
        const real_t v_flow_ang = utils::as_real(model.v_flow_ang);

        return {z_ref, u_ref, h_flow_ang, v_flow_ang};
    }
}

#endif // VENTUSGEN_PROCESS_PROFILES_API_H
