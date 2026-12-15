//
// Affine conditioning utilities for velocity time series.
// Provides inline functions to apply rotation and mean offset to
// velocity data using grid::VelocityLayout.

#ifndef VENTUSGEN_PROCESS_KERNEL_AFFINE_H
#define VENTUSGEN_PROCESS_KERNEL_AFFINE_H

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../grid/velocity_layout.h"

namespace ventusgen::conditioning {
    inline void add_rotation(const real_t h_ang, const real_t v_ang, Eigen::Ref<MatrixXr> vel_ts) {
        const auto n_points = vel_ts.cols() / wind_comps;
        const int64 n_times = vel_ts.rows();

        if (v_ang == 0 && h_ang == 0) {
            return;
        }
        const auto h_rad = h_ang * runtime::d2r;
        const auto v_rad = v_ang * runtime::d2r;
        const real_t cos_h = std::cos(h_rad);
        const real_t sin_h = std::sin(h_rad);
        const real_t cos_v = std::cos(v_rad);
        const real_t sin_v = std::sin(v_rad);
        const real_t r00 = cos_h * cos_v,  r01 = -sin_h,   r02 = -cos_h * sin_v;
        const real_t r10 = sin_h * cos_v,  r11 =  cos_h,   r12 = -sin_h * sin_v;
        const real_t r20 = sin_v,                          r22 = cos_v; // r21 == 0

        VectorXr u_new(n_times);
        VectorXr v_new(n_times);
        VectorXr w_new(n_times);
        for (int64 i_point = 0; i_point < n_points; ++i_point) {
            // Extract zero-copy time-series column vectors for u, v, and w at this point.
            auto u_col = vel_ts.col(u_comp * n_points + i_point);
            auto v_col = vel_ts.col(v_comp * n_points + i_point);
            auto w_col = vel_ts.col(w_comp * n_points + i_point);

            // Perform matrix-vector multiplication.
            u_new.noalias() = r00 * u_col + r01 * v_col + r02 * w_col;
            v_new.noalias() = r10 * u_col + r11 * v_col + r12 * w_col;
            w_new.noalias() = r20 * u_col               + r22 * w_col;

            // Write the results back to the original matrix.
            vel_ts.col(u_comp * n_points + i_point)     = u_new;
            vel_ts.col(v_comp * n_points + i_point)     = v_new;
            vel_ts.col(w_comp * n_points + i_point)     = w_new;
        }
    }

    inline void add_rotation(const grid::VelocityLayout &velocity_layout, MatrixXr &vel_ts) {
        const auto prof = velocity_layout.profile;
        const auto n_points = vel_ts.cols() / wind_comps;
        const int64 n_times = vel_ts.rows();

        if (prof == ProfileModel::usr
            // || prof == ProfileModel::ts
            ) {
            const VectorXr v_rads = velocity_layout.get_expanded_v_angle_vector() * runtime::d2r;
            const VectorXr h_rads = velocity_layout.get_expanded_h_angle_vector() * runtime::d2r;
            const auto cos_hs = h_rads.array().cos();
            const auto sin_hs = h_rads.array().sin();
            const auto cos_vs = v_rads.array().cos();
            const auto sin_vs = v_rads.array().sin();

            const VectorXr r00s = cos_hs * cos_vs,  r01s = -sin_hs,  r02s = -cos_hs * sin_vs;
            const VectorXr r10s = sin_hs * cos_vs,  r11s =  cos_hs,  r12s = -sin_hs * sin_vs;
            const VectorXr r20s = sin_vs,                            r22s = cos_vs;  // r21s == 0

            VectorXr u_new(n_times);
            VectorXr v_new(n_times);
            VectorXr w_new(n_times);
            for (int64 i_point = 0; i_point < n_points; ++i_point) {
                // Extract zero-copy time-series column vectors for u, v, and w at this point.
                auto u_col = vel_ts.col(u_comp * n_points + i_point);
                auto v_col = vel_ts.col(v_comp * n_points + i_point);
                auto w_col = vel_ts.col(w_comp * n_points + i_point);

                // Perform matrix-vector multiplication.
                u_new.noalias() = r00s(i_point) * u_col + r01s(i_point) * v_col + r02s(i_point) * w_col;
                v_new.noalias() = r10s(i_point) * u_col + r11s(i_point) * v_col + r12s(i_point) * w_col;
                w_new.noalias() = r20s(i_point) * u_col +                         r22s(i_point) * w_col;

                // Write the results back to the original matrix.
                vel_ts.col(u_comp * n_points + i_point)     = u_new;
                vel_ts.col(v_comp * n_points + i_point)     = v_new;
                vel_ts.col(w_comp * n_points + i_point)     = w_new;
            }
        } else {
            const auto v_ang = velocity_layout.get_v_angle(PointType::regular)(0);
            const auto h_ang = velocity_layout.get_h_angle(PointType::regular)(0);
            add_rotation(h_ang, v_ang, vel_ts);
        }
    }

    inline void add_mean(const grid::VelocityLayout &velocity_layout, MatrixXr &vel_ts)
    {
        const auto n_points = vel_ts.cols() / wind_comps;
        vel_ts.leftCols(n_points).array() += velocity_layout.get_expanded_velocity_vector().transpose().replicate(vel_ts.rows(), 1).array();
    }

    // Applies the complete affine conditioning.  The mean has to be added before
    // the rotation: the rotation then acts on the mean flow and the fluctuations
    // together, so the order is part of the numerical contract.
    inline void apply_affine(const grid::VelocityLayout &velocity_layout, MatrixXr &vel_ts)
    {
        add_mean(velocity_layout, vel_ts);
        add_rotation(velocity_layout, vel_ts);
    }
}

#endif // VENTUSGEN_PROCESS_KERNEL_AFFINE_H
