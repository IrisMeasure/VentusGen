// AeroDyn full-field file writer (.bts)
// Directly translated for original TurbSim Fortran code.

#ifndef VENTUSGEN_IO_OUTPUT_TURBSIM_BTS_H
#define VENTUSGEN_IO_OUTPUT_TURBSIM_BTS_H

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>

#include <Eigen/Dense>
#include <fmt/format.h>

#include "output_context.h"
#include "../../core/aliases.h"
#include "../../process/grid/spectral_grid.h"
#include "../../process/grid/grid_topology.h"
#include "../../process/grid/velocity_layout.h"

namespace ventusgen::io {
    struct ScalarOffset {
        std::array<float, wind_comps> vel_scaler {};
        std::array<float, wind_comps> vel_offset {};
    };

    inline ScalarOffset cal_scalar_offset(const Eigen::Ref<const MatrixXr> vel_ts, const int64 n_points, const int64 n_out_times)
    {
        std::array vel_max = {std::numeric_limits<real_t>::lowest(),
                                    std::numeric_limits<real_t>::lowest(),
                                    std::numeric_limits<real_t>::lowest()};
        std::array vel_min = {std::numeric_limits<real_t>::max(),
                                                    std::numeric_limits<real_t>::max(),
                                                    std::numeric_limits<real_t>::max()};

        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            for (int i_point = 0; i_point < n_points; ++i_point) {
                for (int i_time = 0; i_time < n_out_times; ++i_time) {
                    real_t vel = vel_ts(i_time, i_point + i_comp * n_points);
                    vel_max[i_comp] = std::max(vel_max[i_comp], vel);
                    vel_min[i_comp] = std::min(vel_min[i_comp], vel);
                }
            }
        }

        constexpr auto int16_max = static_cast<float>(std::numeric_limits<int16_t>::max());
        constexpr auto int16_min = static_cast<float>(std::numeric_limits<int16_t>::lowest());
        constexpr float int16_range = int16_max - int16_min;

        std::array<float, wind_comps> vel_scaler {};
        std::array<float, wind_comps> vel_offset {};

        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            if (vel_min[i_comp] == vel_max[i_comp]) {
                vel_scaler[i_comp] = 1.0;
            } else {
                vel_scaler[i_comp] = int16_range / (vel_max[i_comp] - vel_min[i_comp]);
            }
            vel_offset[i_comp] = int16_min - vel_scaler[i_comp] * vel_min[i_comp];
        }

        return {.vel_scaler = vel_scaler, .vel_offset = vel_offset};
    }


    inline Status write_turbsim_bts(WriteBundle &bundle, const OutputContext &ctx)
    {
        const auto& [spectral_grid, grid, velocity_layout, vel_ts, model, profile, met, iec, rng, app_metric] = ctx;
        auto& out_file = bundle.files[0].stream;

        const auto n_points = static_cast<std::int32_t>(grid.get_num_points(PointType::all));
        const auto n_tower_output = static_cast<std::int32_t>(grid.get_num_points(PointType::tower_output));
        const auto n_reg_points = static_cast<std::int32_t>(grid.get_num_points(PointType::regular));
        const auto n_out_times = static_cast<std::int32_t>(spectral_grid.n_out_times);

        // use the visible tower count (PointType::tower_output), not the
        // simulated tower count.  When even NumGrid_Y has no base tower points,
        // TurbSim simulates one hidden (0,0) point for RNG/coherence parity but
        // writes no tower record (NTwrIndx=0).  That point is the last column of
        // the simulated tower range and must not be exported here.
        // TurbSim writes the tower block as NTwrPts + 1 only when NTwrPts > 0.
        // For odd NumGrid_Y the first tower record duplicates the regular grid
        // bottom-centre point (it is not a new simulated point).  For even ny
        // with base tower points, make_tower_grid includes the bottom point, so
        // the visible count is the output count.  Verified against TurbSim:
        // nz=9/ny=9 -> 0; nz=101/ny=9 -> 2 (NTwrPts=1 + duplicate).
        const bool add_tower_duplicate = (grid.get_num_y() % 2 == 1) && n_tower_output > 0;
        const auto n_tower = static_cast<std::int32_t>(n_tower_output + (add_tower_duplicate ? 1 : 0));
        const int64 tower_bottom_regular_idx = (grid.get_num_y() - 1) / 2; // z index 0, y centre

        constexpr auto int16_max = static_cast<float>(std::numeric_limits<int16_t>::max());
        constexpr auto int16_min = static_cast<float>(std::numeric_limits<int16_t>::lowest());

        const auto [vel_scaler, vel_offset] = cal_scalar_offset(vel_ts, n_points, n_out_times);

        const std::int16_t file_id = spectral_grid.periodic ? 8 : 7;
        write_binary(out_file, static_cast<std::int16_t>(file_id));
        write_binary(out_file, static_cast<std::int32_t>(grid.get_num_z()));
        write_binary(out_file, static_cast<std::int32_t>(grid.get_num_y()));
        write_binary(out_file, static_cast<std::int32_t>(n_tower));
        write_binary(out_file, static_cast<std::int32_t>(n_out_times));
        write_binary(out_file, static_cast<float>(grid.get_z_res()));
        write_binary(out_file, static_cast<float>(grid.get_y_res()));
        write_binary(out_file, static_cast<float>(spectral_grid.delta_time));
        write_binary(out_file, static_cast<float>(velocity_layout.u_hub));
        write_binary(out_file, static_cast<float>(velocity_layout.z_hub));
        write_binary(out_file, static_cast<float>(grid.get_z_bottom()));

        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            write_binary(out_file, vel_scaler[i_comp]);
            write_binary(out_file, vel_offset[i_comp]);
        }

        const auto [date, time] = utils::get_datetime();
        const std::string description = fmt::format("This full-field file was generated by {} v{} on {} at {}.",
            AppMetrics::app_name, AppMetrics::app_version, date, time);
        const auto desc_len = static_cast<std::int32_t>(description.length());

        write_binary(out_file, desc_len);
        if (desc_len > 0) { write_binary(out_file, description); }

        auto normalize_vel = [=](const std::array<real_t, wind_comps> vels) -> std::array<std::int16_t, wind_comps> {
            std::array<std::int16_t, wind_comps> normed_vels {};
            for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
                const auto temp = vel_scaler[i_comp] * vels[i_comp] + vel_offset[i_comp];
                const auto clamped =  std::clamp(static_cast<float>(temp), int16_min, int16_max);
                normed_vels[i_comp] = static_cast<int16_t>(std::lround(clamped));
            }
            return normed_vels;
        };

        const std::int32_t n_out_dof = wind_comps * (n_reg_points + n_tower);
        const std::int32_t n_reg_dof = wind_comps * n_reg_points;
        Eigen::Array<std::int16_t, Eigen::Dynamic, 1> temp_array(n_out_dof);
        const int tower_start_idx = static_cast<int>(n_reg_points + grid.get_num_points(PointType::unique_hub));

        auto process_points = [&] (const int i_time, const int start, const int count, const int offset_base) {
            for (int i_point = 0; i_point < count; ++i_point) {
                const int pt = start + i_point;
                const std::array vels = { vel_ts(i_time, pt + u_comp * n_points),
                                          vel_ts(i_time, pt + v_comp * n_points),
                                          vel_ts(i_time, pt + w_comp * n_points) };
                const auto normed_vels = normalize_vel(vels);
                const int arr_offset = offset_base + wind_comps * i_point;
                temp_array[arr_offset + u_comp] = normed_vels[u_comp];
                temp_array[arr_offset + v_comp] = normed_vels[v_comp];
                temp_array[arr_offset + w_comp] = normed_vels[w_comp];
            }
        };

        for (int i_time = 0; i_time < spectral_grid.n_out_times; i_time++) {
            process_points(i_time, 0, n_reg_points, 0);
            if (add_tower_duplicate) {
                // Tower record 0 is the existing regular bottom-centre point.
                process_points(i_time, tower_bottom_regular_idx, 1, n_reg_dof);
                process_points(i_time, tower_start_idx, n_tower_output, n_reg_dof + wind_comps);
            } else {
                process_points(i_time, tower_start_idx, n_tower_output, n_reg_dof);
            }
            write_binary(out_file, temp_array);
        }

        return {};
    }
}

#endif // VENTUSGEN_IO_OUTPUT_TURBSIM_BTS_H
