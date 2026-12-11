//
// Defines the UniformProfile class for a uniform wind speed profile and provides
// make_uniform_profile to construct it from input parameters.
//

#ifndef VENTUSGEN_UNIFORM_H
#define VENTUSGEN_UNIFORM_H

#include <Eigen/Dense>

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"


namespace ventusgen::profile {

    struct UniformProfile: Profile {
        UniformProfile(const real_t z_ref, const real_t u_ref, const real_t h_flow_ang, const real_t v_flow_ang):
            Profile(ProfileModel::uniform, z_ref, u_ref, h_flow_ang, v_flow_ang) {}

        UniformProfile(UniformProfile&&) = default;
        UniformProfile& operator=(UniformProfile&&) = default;
        UniformProfile(const UniformProfile&) = delete;
        UniformProfile& operator=(const UniformProfile&) = delete;
        ~UniformProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override{ return u_ref; }
        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override { return VectorXr::Constant(z.size(), u_ref); }
        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), h_flow_ang); }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }
    };

    inline UniformProfile make_uniform_profile(const InputParameters &inputs) {
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;

        const real_t z_ref = utils::as_real(met.ref_ht);
        const real_t u_ref = utils::as_real(met.u_ref);
        const real_t h_flow_ang = utils::as_real(model.h_flow_ang);
        const real_t v_flow_ang = utils::as_real(model.v_flow_ang);

        return {z_ref, u_ref, h_flow_ang, v_flow_ang};
    }

}

#endif // VENTUSGEN_UNIFORM_H
