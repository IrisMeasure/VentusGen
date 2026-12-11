//
// Defines the IecProfile class and make_iec_profile factory for IEC wind profiles.

#ifndef VENTUSGEN_PROCESS_PROFILES_IEC_H
#define VENTUSGEN_PROCESS_PROFILES_IEC_H

#include <cmath>

#include <Eigen/Dense>

#include "base.h"
#include "../common.h"
#include "../iec_common.h"
#include "../spec_related.h"
#include "../../core/aliases.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::profile {
    struct IecProfile : Profile {
        real_t pl_exp{};
        real_t z0{};
        real_t hub_ht{};
        real_t rotor_bottom{};
        real_t rotor_top{};
        real_t log_denom{};
        real_t u_hub{};

        IecProfile(const real_t z_ref, const real_t u_ref, const real_t h_flow_ang, const real_t v_flow_ang,
                   const real_t pl_exp, const real_t z0, const real_t hub_ht, const real_t rotor_diameter) :
                                          Profile(ProfileModel::iec, z_ref, u_ref, h_flow_ang, v_flow_ang),
                                          pl_exp(pl_exp),
                                          z0(z0),
                                          hub_ht(hub_ht),
                                          rotor_bottom(hub_ht - 0.5_r * rotor_diameter),
                                          rotor_top(hub_ht + 0.5_r * rotor_diameter),
                                          log_denom(hub_ht > 0.0_r && z0 > 0.0_r ? std::log(hub_ht / z0) : 0.0_r),
                                          u_hub(ref_speed(hub_ht, u_ref, z_ref, pl_exp, z0, rotor_diameter)) {}
        
        IecProfile(IecProfile&&) = default;
        IecProfile& operator=(IecProfile&&) = default;
        IecProfile(const IecProfile&) = delete;
        IecProfile& operator=(const IecProfile&) = delete;
        ~IecProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override {
            if (z == hub_ht) { return u_hub; }
            if (z < rotor_bottom || z > rotor_top) {
                return log_prof(z);
            }
            return pl_prof(z);
        }

        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override {
           return (z.array() < rotor_bottom || z.array() > rotor_top)
            .select(log_prof(z), pl_prof(z)).matrix();
        }

        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), h_flow_ang); }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }

    private:
        // TurbSim first computes p%UHub from (URef, RefHt), then evaluates the
        // main grid profile with (UHub, HubHt) (TS_FileIO.f90:789-792,
        // TurbSim.f90:147).
        [[nodiscard]] static real_t ref_speed(const real_t z, const real_t u_ref, const real_t z_ref,
                                              const real_t pl_exp, const real_t z0, const real_t rotor_diameter) {
            if (z == z_ref) { return u_ref; }
            if (z <= 0.0_r || z_ref <= 0.0_r) { return 0.0_r; }
            if (std::abs(z - z_ref) <= 0.5_r * rotor_diameter) {
                return u_ref * std::pow(z / z_ref, pl_exp);
            }
            const real_t denom = std::log(z_ref / z0);
            if (z0 > 0.0_r && std::abs(denom) > 1e-12_r) {
                return u_ref * std::log(z / z0) / denom;
            }
            return 0.0_r;
        }

        [[nodiscard]] real_t log_prof(const real_t z) const {
            if (z <= 0.0_r || z0 <= 0.0_r || log_denom <= 0.0_r) {
                return 0.0_r;
            }
            // Mod: TurbSim extrapolates LOG below Z0 and can return a negative
            // wind speed; VentusGen floors it at 0 (near-ground speed should approach
            // 0, not reverse).
            const real_t value = u_hub * std::log(z / z0) / log_denom;
            return value > 0.0_r ? value : 0.0_r;
        }

        [[nodiscard]] VectorXr log_prof(const VectorXr &z) const {
            if (z0 <= 0.0_r || log_denom <= 0.0_r) {
                return VectorXr::Zero(z.size());
            }
            const ArrayXr temp = u_hub * ((z.array().cwiseMax(runtime::normal_min) / z0).log()) / log_denom;
            return ((z.array() <= 0.0_r) || (temp < 0.0_r)).select(0.0_r, temp).matrix();
        }

        [[nodiscard]] real_t pl_prof(const real_t z) const {
            if (z <= 0.0_r || hub_ht <= 0.0_r) {
                return 0.0_r;
            }
            return u_hub * std::pow(z / hub_ht, pl_exp);
        }

        [[nodiscard]] VectorXr pl_prof(const VectorXr &z) const {
            if (hub_ht <= 0.0_r) {
                return VectorXr::Zero(z.size());
            }
            const ArrayXr temp = u_hub * (z.array().cwiseMax(0.0_r) / hub_ht).pow(pl_exp);
            return (z.array() <= 0.0_r).select(0.0_r, temp).matrix();
        }
    };

    inline IecProfile make_iec_profile(const InputParameters &inputs) {
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        const real_t z_ref = utils::as_real(met.ref_ht);
        const real_t u_ref = utils::as_real(met.u_ref);
        const real_t h_flow_ang = utils::as_real(model.h_flow_ang);
        const real_t v_flow_ang = utils::as_real(model.v_flow_ang);

        const auto turb_model = get_turb_model(inputs);
        const real_t z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(turb_model));
        const real_t grid_width = utils::as_real(model.grid_width);
        const real_t grid_height = utils::as_real(model.grid_height);
        const real_t hub_ht = utils::as_real(model.hub_ht);
        const real_t rotor_diameter = std::min(grid_width, grid_height);

        // todo: pl_exp also requires rich_no. Perhaps validation stage needs to be handled?
        const real_t orig_rich_no = utils::as_real_opt(non_iec_met.rich_no).value_or(0.0);
        const auto rich_no = process_rich_no(turb_model, orig_rich_no);
        const auto standard = get_iec_standard(inputs);
        const auto [velocity_class, wind_type] = get_iec_wind(inputs);
        const real_t pl_exp = utils::as_real_opt(met.pl_exp).value_or(
            get_default_pl_exp(turb_model, wind_type, standard, rich_no));

        // todo: This has failure concerns. Suggest returning Result<T>
        return {z_ref, u_ref, h_flow_ang, v_flow_ang, pl_exp, z0, hub_ht, rotor_diameter};
    }

}


#endif // VENTUSGEN_PROCESS_PROFILES_IEC_H
