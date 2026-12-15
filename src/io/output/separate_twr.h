// Separate tower writer (.twr), may not be supported in the future.
// Directly translated for original TurbSim Fortran code.

#ifndef VENTUSGEN_IO_OUTPUT_SEPARATE_TWR_H
#define VENTUSGEN_IO_OUTPUT_SEPARATE_TWR_H

#include <fstream>
#include <cstdint>
#include <filesystem>

#include <Eigen/Dense>

#include "output_context.h"
#include "../../core/aliases.h"
#include "../../process/conditioning/iec_specs.h"
#include "../../process/grid/grid_topology.h"
#include "../../process/grid/velocity_layout.h"
#include "../../process/grid/spectral_grid.h"

namespace ventusgen::io {
    inline Status write_separate_twr(WriteBundle &bundle, const OutputContext &ctx)
    {
        const auto& [spectral_grid, grid, velocity_layout, vel_ts, model, profile, met, iec, rng, app_metric] = ctx;
        auto& out_file = bundle.files[0].stream;

        const auto n_points = static_cast<std::int32_t>(grid.get_num_points(PointType::all));
        const auto n_reg_points = static_cast<std::int32_t>(grid.get_num_points(PointType::regular));
        const auto n_times = spectral_grid.n_times;
        const auto n_out_times = static_cast<std::int32_t>(spectral_grid.n_out_times);
        const auto n_tower_output = static_cast<std::int32_t>(grid.get_num_points(PointType::tower_output));
        // visible tower count only; the hidden even-ny (0,0) point is
        // simulated for RNG/coherence parity but has no .twr record.
        // Same boundary rule as the BTS writer: no tower block when NTwrPts==0;
        // for odd ny and NTwrPts>0, record 0 duplicates the regular bottom-centre.
        const bool add_tower_duplicate = (grid.get_num_y() % 2 == 1) && n_tower_output > 0;
        const auto n_tower = static_cast<std::int32_t>(n_tower_output + (add_tower_duplicate ? 1 : 0));

        // TurbSim disables tower output when there are no tower points below
        // the grid; its pre-flight check still creates the .twr file, so the
        // result is an existing 0-byte file with no header.  The output stream
        // has already been truncated by the output manager, so returning here
        // reproduces that exactly.
        if (n_tower == 0) { return {}; }

        const int tower_bottom_regular_idx = static_cast<int>((grid.get_num_y() - 1) / 2);

        // Mod: TurbSim computes this normalization from the pre-rotation (streamline)
        // field; VentusGen uses the post-rotation (output) field so the header matches
        // the stored data. The reconstructed field is unchanged.
        const real_t u_hub = velocity_layout.u_hub;
        const real_t temp_u = std::max(std::abs(vel_ts.leftCols(n_points).maxCoeff() - u_hub),
                                      std::abs(vel_ts.leftCols(n_points).minCoeff() - u_hub));


        const int64 hub_idx = grid.get_hub_global_idx();
        std::array<real_t, wind_comps> sigmas {};
        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            sigmas[i_comp] = conditioning::cal_point_sigma(vel_ts.middleCols(n_points * i_comp + hub_idx, 1), n_times)(0);
        }
        const auto new_u_sigma = std::max(sigmas[u_comp], 0.05_r * temp_u);
        constexpr real_t fixed_tol = 0.01_r;    // 0.01_r = 100.0 * TurbSim::Tolerance
        const std::array turb_intensities {
            std::max(fixed_tol, new_u_sigma) / u_hub,
            std::max({fixed_tol, sigmas[v_comp],
                0.05_r * std::abs(vel_ts.middleCols(n_points, n_points).maxCoeff()),
                0.05_r * std::abs(vel_ts.middleCols(n_points, n_points).minCoeff())}) / u_hub,
            std::max({fixed_tol, sigmas[w_comp],
                0.05_r * std::abs(vel_ts.rightCols(n_points).maxCoeff()),
                0.05_r * std::abs(vel_ts.rightCols(n_points).minCoeff())}) / u_hub,
        };

        const std::array scaler = {
            1000.0_r / (turb_intensities[u_comp] * u_hub),
           -1000.0_r / (turb_intensities[v_comp] * u_hub),  // Bladed convention is positive V is pointed along negative Y (IEC turbine coordinate)
            1000.0_r / (turb_intensities[w_comp] * u_hub)
        };
        const std::array offset = {1000.0_r / turb_intensities[u_comp], 0.0_r, 0.0_r};


        write_binary(out_file, static_cast<float>(grid.get_z_res())); // grid spacing in vertical direction, in m
        write_binary(out_file, static_cast<float>(spectral_grid.delta_time * u_hub)); // grid spacing in longitudinal direction, in m
        write_binary(out_file, static_cast<float>(grid.get_z_bottom())); // vertical location of the highest tower grid point in m
        write_binary(out_file, static_cast<std::int32_t>(n_out_times)); // number of points in alongwind direction
        write_binary(out_file, static_cast<std::int32_t>(n_tower)); // number of grid points vertically
        write_binary(out_file, static_cast<float>(u_hub)); // the mean wind speed at hub height in m/s
        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            write_binary(out_file, static_cast<float>(100.0_r * turb_intensities[i_comp]));
        } // turbulence intensities (%)

        const std::int32_t n_tower_dof = wind_comps * n_tower;
        Eigen::Array<std::int16_t, Eigen::Dynamic, 1> temp_array(n_tower_dof);

        auto normalize_vel = [=](const std::array<real_t, wind_comps> vels) {
            std::array<std::int16_t, wind_comps> normed_vels {};
            for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
                normed_vels[i_comp] = static_cast<std::int16_t>(std::lround(scaler[i_comp] * vels[i_comp] - offset[i_comp]));
            }
            return normed_vels;
        };

        const int tower_start_idx = static_cast<int>(n_reg_points + grid.get_num_points(PointType::unique_hub));
        auto write_tower_point = [&](const int i_time, const int pt, const int arr_offset) {
            const std::array vels = {vel_ts(i_time, pt + u_comp * n_points),
                                     vel_ts(i_time, pt + v_comp * n_points),
                                     vel_ts(i_time, pt + w_comp * n_points)};
            const auto normed_vels = normalize_vel(vels);
            std::memcpy(temp_array.data() + arr_offset, normed_vels.data(), sizeof(std::int16_t) * wind_comps);
        };
        for (int i_time = 0; i_time < spectral_grid.n_out_times; i_time++) {
            int arr_offset = 0;
            if (add_tower_duplicate) {
                write_tower_point(i_time, tower_bottom_regular_idx, arr_offset);
                arr_offset += wind_comps;
            }
            for (int i_tower_point = 0; i_tower_point < n_tower_output; ++i_tower_point) {
                write_tower_point(i_time, tower_start_idx + i_tower_point, arr_offset + wind_comps * i_tower_point);
            }
            write_binary(out_file, temp_array);
        }
        return {};
    }
}

#endif // VENTUSGEN_IO_OUTPUT_SEPARATE_TWR_H
