//
// Defines the power-law wind speed profile (PlProfile) and the make_pl_profile factory function.

#ifndef VENTUSGEN_PROCESS_PROFILES_PL_H
#define VENTUSGEN_PROCESS_PROFILES_PL_H

#include <Eigen/Dense>

#include "base.h"
#include "../common.h"
#include "../iec_common.h"
#include "../spec_related.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"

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

    inline PlProfile make_pl_profile(const InputParameters &inputs) {
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        const real_t z_hub = utils::as_real(model.hub_ht);
        // Only when the turbulence model is IECKAI and the wind type is xEWMn, value_or may be executed here.
        const real_t z_ref = utils::as_real_opt(met.ref_ht).value_or(runtime::unused);
        const real_t u_ref = utils::as_real_opt(met.u_ref).value_or(runtime::unused);
        const real_t h_flow_ang = utils::as_real(model.h_flow_ang);
        const real_t v_flow_ang = utils::as_real(model.v_flow_ang);

        const auto standard = get_iec_standard(inputs);
        const auto [velocity_class, wind_type] = get_iec_wind(inputs);
        const auto turb_model = get_turb_model(inputs);

        const real_t orig_rich_no = utils::as_real_opt(non_iec_met.rich_no).value_or(0.0);
        const auto rich_no = process_rich_no(turb_model, orig_rich_no);

        const real_t default_pl_exp = get_default_pl_exp(turb_model, wind_type, standard, rich_no);
        const real_t pl_exp = utils::as_real_opt(met.pl_exp).value_or(default_pl_exp);

        // Apply override for xEWMn
        if (turb_model == TurbModel::ieckai && wind_type >= IECWindType::ewm1) {
            real_t u_hub;
            if (velocity_class == 1) {
                u_hub = 50.0_r;
            } else if (velocity_class == 2) {
                u_hub = 42.5_r;
            } else {
                u_hub = 37.5_r;
            }
            if (wind_type == IECWindType::ewm1) {
                u_hub *= 0.8_r;
            }
            return {z_hub, u_hub, h_flow_ang, v_flow_ang, pl_exp};
        }

        return {z_ref, u_ref, h_flow_ang, v_flow_ang, pl_exp};
    }

}

#endif // VENTUSGEN_PROCESS_PROFILES_PL_H
