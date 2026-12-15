//
// Velocity layout for the grid process.  Defines VelocityLayout to store reference, hub, and
// profile-derived velocity/angle vectors and point counts, and provides make_velocity_grid to
// build a VelocityLayout from the resolved grid space and profile spec, the grid topology, and
// a profile.

#ifndef VENTUSGEN_PROCESS_GRID_VELOCITY_LAYOUT_H
#define VENTUSGEN_PROCESS_GRID_VELOCITY_LAYOUT_H

#include <cmath>

#include "grid_topology.h"
#include "../../core/aliases.h"
#include "../../core/enums.h"
#include "../../resolver/specs.h"
#include "../profiles/profiles.h"

namespace ventusgen::grid {
    struct VelocityLayout
    {
        real_t z_ref{};
        real_t u_ref{};
        real_t z_hub{};
        real_t u_hub{};
        // TurbSim's equivalent power-law exponent for non-PL/IEC profiles:
        // ln(U(HubHt+R/2)/U(HubHt)) / ln((HubHt+R/2)/HubHt).
        real_t pl_exp_equiv{};
        VectorXr u_vels {};
        VectorXr h_angs {};
        VectorXr v_angs {};
        // todo: this appears to violate the single source of truth
        int64 num_z {}, num_unique_hub {}, num_tower {}, num_tower_output {}, num_unique_user {};
        int64 num_y {};
        int64 num_regular {};
        int64 num_discrete {};
        ProfileModel profile {};

        [[nodiscard]] auto get_slice(const VectorXr& vec, const PointType pt) const
        {
            switch (pt) {
            case PointType::all:         return vec.head(vec.size());
            case PointType::regular:     return vec.head(num_z);
            case PointType::discrete:    return vec.tail(num_discrete);
            case PointType::unique_hub:  return vec.segment(num_z, num_unique_hub);
            case PointType::tower:       return vec.segment(num_z + num_unique_hub, num_tower);
            case PointType::tower_output: return vec.segment(num_z + num_unique_hub, num_tower_output);
            case PointType::unique_user: return vec.tail(num_unique_user);
            }
            return vec.head(vec.size());
        }

        [[nodiscard]] auto get_velocity(const PointType pt = PointType::all) const
        {
            return get_slice(u_vels, pt);
        }

        // Theoretically, h_ang and v_ang for some wind profiles are constants. However, the overhead of get_h_angle(PointType::regular)(0) is negligible
        [[nodiscard]] auto get_h_angle(const PointType pt = PointType::all) const
        {
            return get_slice(h_angs, pt);
        }

        [[nodiscard]] auto get_v_angle(const PointType pt = PointType::all) const
        {
            return get_slice(v_angs, pt);
        }

        [[nodiscard]] VectorXr get_expanded_reg_velocity_vector() const {
            return get_velocity(PointType::regular).transpose().replicate(num_y, 1).reshaped();
        }

        [[nodiscard]] VectorXr get_expanded_velocity_vector() const {
            VectorXr full_2d_profile(num_regular + num_discrete);
            full_2d_profile << get_expanded_reg_velocity_vector(), get_velocity(PointType::discrete);
            return full_2d_profile;
        }

        [[nodiscard]] VectorXr get_expanded_reg_h_angle_vector() const {
            return get_h_angle(PointType::regular).transpose().replicate(num_y, 1).reshaped();
        }

        [[nodiscard]] VectorXr get_expanded_h_angle_vector() const {
            VectorXr full_2d_profile(num_regular + num_discrete);
            full_2d_profile << get_expanded_reg_h_angle_vector(), get_h_angle(PointType::discrete);
            return full_2d_profile;
        }

        [[nodiscard]] VectorXr get_expanded_reg_v_angle_vector() const {
            return get_v_angle(PointType::regular).transpose().replicate(num_y, 1).reshaped();
        }

        [[nodiscard]] VectorXr get_expanded_v_angle_vector() const {
            VectorXr full_2d_profile(num_regular + num_discrete);
            full_2d_profile << get_expanded_reg_v_angle_vector(), get_v_angle(PointType::discrete);
            return full_2d_profile;
        }
    };

    // The layout metadata and the equivalent power-law exponent come from the
    // resolved specs; the effective reference speed still comes from the profile
    // object, which this function already evaluates for the velocity and angle
    // vectors.  The spec carries the same reference state, but moving this read to
    // the spec is a separate change that must prove bit equality for every
    // profile model.
    inline VelocityLayout make_velocity_grid(const resolver::GridSpec::Space& space,
                                             const resolver::ProfileSpec& spec,
                                             const resolver::ProfileEvalSpec& eval,
                                             const GridTopology& grid, const profile::Profile& prof)
    {
        const auto reg_z_coord_slice = grid.get_reg_z_coord_slice();
        const VectorXr dis_z_coords = grid.get_dis_z_coords();

        const auto num_z = grid.get_num_z();
        const auto num_y = grid.get_num_y();
        const auto num_regular = grid.get_num_points(PointType::regular);
        const auto num_hub = grid.get_num_points(PointType::unique_hub);
        const auto num_tower = grid.get_num_points(PointType::tower);
        const auto num_tower_output = grid.get_num_points(PointType::tower_output);
        const auto num_unique_user = grid.get_num_points(PointType::unique_user);
        const auto num_dis = num_hub + num_tower + num_unique_user;

        auto combine_profile = [&](auto&& profile_fn) -> VectorXr {
            const VectorXr reg_data = profile_fn(reg_z_coord_slice);
            const VectorXr dis_data = num_dis ? profile_fn(dis_z_coords) : VectorXr{};
            VectorXr result(num_z + num_dis);
            if (num_dis > 0) {
                result << reg_data, dis_data;
            } else {
                result = reg_data;
            }
            return result;
        };
        VectorXr u_vels = combine_profile([&](const VectorXr& z) { return prof(z); });
        VectorXr h_angs = combine_profile([&](const VectorXr& z) { return prof.h_ang_profile(z); });
        VectorXr v_angs = combine_profile([&](const VectorXr& z) { return prof.v_ang_profile(z); });

        const auto z_hub = space.z_hub;
        const auto u_hub = prof(z_hub);

        return VelocityLayout{
            .z_ref = spec.ref_ht,
            .u_ref = prof.u_ref,
            .z_hub = z_hub,
            .u_hub = u_hub,
            .pl_exp_equiv = eval.pl_exp_equiv,
            .u_vels = std::move(u_vels),
            .h_angs = std::move(h_angs),
            .v_angs = std::move(v_angs),
            .num_z = num_z,
            .num_unique_hub = num_hub,
            .num_tower = num_tower,
            .num_tower_output = num_tower_output,
            .num_unique_user = num_unique_user,
            .num_y = num_y,
            .num_regular = num_regular,
            .num_discrete = num_hub + num_tower + num_unique_user,
            .profile = spec.model
        };
    }
}

#endif // VENTUSGEN_PROCESS_GRID_VELOCITY_LAYOUT_H
