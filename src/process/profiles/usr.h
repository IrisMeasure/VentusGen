//
// User-defined wind profile support for TurbSim; defines UsrProfile and make_usr_profile.

#ifndef VENTUSGEN_PROCESS_PROFILES_USR_H
#define VENTUSGEN_PROCESS_PROFILES_USR_H

#include <array>
#include <Eigen/Dense>

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/utils.h"
#include "../../io/input/user_data.h"
#include "../../math/interpolation.h"
#include "../../resolver/specs.h"

namespace ventusgen::profile {
    struct UsrProfile : Profile {
        std::array<real_t, wind_comps> std_scale {};
        VectorXr usr_z {};
        VectorXr usr_u {};
        VectorXr usr_wind_dir {};
        VectorXr usr_sigma {};
        VectorXr usr_length_scale {};

        UsrProfile(const real_t z_ref, const real_t u_ref, const real_t h_flow_ang, const real_t v_flow_ang,
            const std::array<real_t, wind_comps> &std_scale,
            VectorXr &&usr_z, VectorXr &&usr_u, VectorXr &&usr_wind_dir, VectorXr &&usr_sigma, VectorXr &&usr_length_scale):
        Profile(ProfileModel::usr, z_ref, u_ref, h_flow_ang, v_flow_ang),
        std_scale(std_scale),
        usr_z(std::move(usr_z)),
        usr_u(std::move(usr_u)),
        usr_wind_dir(std::move(usr_wind_dir)),
        usr_sigma(std::move(usr_sigma)),
        usr_length_scale(std::move(usr_length_scale))
        {
            this->u_ref = UsrProfile::operator()(z_ref);
        }
        
        UsrProfile(UsrProfile&&) = default;
        UsrProfile& operator=(UsrProfile&&) = default;
        UsrProfile(const UsrProfile&) = delete;
        UsrProfile& operator=(const UsrProfile&) = delete;
        ~UsrProfile() override = default;

        [[nodiscard]] real_t operator()(const real_t z) const override {
            return math::interpolation::linear_interpolate(z, usr_z, usr_u);
        }

        [[nodiscard]] VectorXr operator()(const VectorXr &z) const override {
            return math::interpolation::linear_interpolate(z, usr_z, usr_u);
        }

        [[nodiscard]] VectorXr h_ang_profile(const VectorXr &z) const override  {
            const VectorXr raw_result = math::interpolation::wrapped_linear_interpolate(z, usr_z, usr_wind_dir);
            VectorXr h_ang_vec = raw_result.unaryExpr([this](real_t val) {
                val += h_flow_ang;
                val -= 360.0_r * std::floor(val / 360.0_r);
                return val;
            });
            return h_ang_vec;
        }
        [[nodiscard]] VectorXr v_ang_profile(const VectorXr &z) const override { return VectorXr::Constant(z.size(), v_flow_ang); }
    };

    inline
    UsrProfile make_usr_profile(const resolver::ProfileSpec& spec, const UserData& user_data) {
        const int64 num_usr_z = spec.usr_num_z;

        const auto& input_df = user_data.profile_df;
        const auto new_df = input_df.resized(num_usr_z).sort_s(0);
        VectorXr usr_z = Eigen::VectorXd::Map(new_df.col_s(0).data(), num_usr_z).cast<real_t>();
        VectorXr usr_u = Eigen::VectorXd::Map(new_df.col_s(1).data(), num_usr_z).cast<real_t>();
        VectorXr usr_wind_dir = Eigen::VectorXd::Map(new_df.col_s(2).data(), num_usr_z).cast<real_t>();
        VectorXr usr_sigma {};
        VectorXr usr_length_scale {};

        // Ensure the angle is within [0, 360)
        // Mod: TurbSim uses [0, 360], so normalize it here
        auto normalize_angle = [](const real_t angle) -> real_t {return angle - 360.0_r * std::floor(angle / 360.0_r);};
        usr_wind_dir = usr_wind_dir.unaryExpr(normalize_angle);

        return {spec.ref_ht,
            spec.u_ref,
            spec.h_ang,
            spec.v_ang,
            spec.usr_std_scale,
            std::move(usr_z),
            std::move(usr_u),
            std::move(usr_wind_dir),
            std::move(usr_sigma),
            std::move(usr_length_scale)};
    }
}
#endif // VENTUSGEN_PROCESS_PROFILES_USR_H
