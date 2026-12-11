//
// Base profile definitions: Profile interface and IEC wind velocity helper.

#ifndef VENTUSGEN_PROCESS_PROFILES_BASE_H
#define VENTUSGEN_PROCESS_PROFILES_BASE_H

#include "../../core/aliases.h"
#include "../../core/enums.h"
#include "../../result/result.h"

namespace ventusgen::profile {
    struct Profile
    {
        ProfileModel profile_model {};
        real_t z_ref {};
        real_t u_ref {};
        real_t h_flow_ang {};
        real_t v_flow_ang {};

        Profile(const ProfileModel prof, const real_t z_ref, const real_t u_ref,
            const real_t h_flow_ang, const real_t v_flow_ang) :
        profile_model(prof), z_ref(z_ref), u_ref(u_ref), h_flow_ang(h_flow_ang), v_flow_ang(v_flow_ang) {}

        Profile(Profile&&) = default;
        Profile& operator=(Profile&&) = default;
        Profile(const Profile&) = delete;
        Profile& operator=(const Profile&) = delete;
        virtual ~Profile() = default;

        [[nodiscard]] virtual real_t operator()(real_t z) const = 0;
        [[nodiscard]] virtual VectorXr operator()(const VectorXr &z) const = 0;
        [[nodiscard]] virtual VectorXr v_ang_profile(const VectorXr &z) const = 0;
        [[nodiscard]] virtual VectorXr h_ang_profile(const VectorXr &z) const = 0;
    };

    Result<real_t> cal_classed_ewm_velocity(real_t height, IECWindType iec_wind,
                                                IECVelocityClass iec_velocity,
                                                real_t hub_height, real_t pl_exp);
}


#endif // VENTUSGEN_PROCESS_PROFILES_BASE_H
