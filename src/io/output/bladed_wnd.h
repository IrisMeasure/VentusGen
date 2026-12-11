// Bladed-style full-field file writer (.wnd)
// Directly translated for original TurbSim Fortran code.

#ifndef VENTUSGEN_IO_OUTPUT_BLADED_WND_H
#define VENTUSGEN_IO_OUTPUT_BLADED_WND_H

#include <fstream>
#include <cstdint>
#include <filesystem>

#include <Eigen/Dense>

#include "output_context.h"
#include "../input/input_parameters.h"
#include "../../core/aliases.h"
#include "../../process/grid/grid_topology.h"
#include "../../process/grid/velocity_layout.h"
#include "../../process/grid/spectral_grid.h"

namespace ventusgen::io {
    inline Status write_bladed_wnd(WriteBundle &bundle, const OutputContext &ctx)
    {
        const auto& [spectral_grid, grid, velocity_layout, vel_ts, inputs, app_metric] = ctx;
        auto& out_file = bundle.files[0].stream;

        const auto n_points = static_cast<std::int32_t>(grid.get_num_points(PointType::all));
        const auto n_reg_points = static_cast<std::int32_t>(grid.get_num_points(PointType::regular));
        const auto n_times = spectral_grid.n_times;
        const auto n_out_times = static_cast<std::int32_t>(spectral_grid.n_out_times);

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
        constexpr real_t fixed_tol = 0.01_r;    // 0.01 = 100.0 * Original TurbSim::Tolerance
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

        write_binary(out_file, static_cast<std::int16_t>(-99)); //  -99 = New Bladed format
        write_binary(out_file, static_cast<std::int16_t>(4));   //  4 = improved von karman (but needed for next 7 inputs)
        write_binary(out_file, static_cast<std::int32_t>(wind_comps));

        const real_t latitude = utils::as_real_opt(inputs.non_iec_meteorological_boundary_conditions.latitude).value_or(runtime::default_latitude);
        write_binary(out_file, static_cast<float>(latitude));  // Latitude (degrees)

        const real_t default_z0 = get_default_z0(get_turb_model(inputs));
        const real_t z0 = utils::as_real_opt(inputs.meteorological_boundary_conditions.z0).value_or(default_z0);

        write_binary(out_file, static_cast<float>(z0));  // Roughness length (m)
        write_binary(out_file, static_cast<float>(grid.get_z_bottom() + grid.get_z_side_length() / 2.0_r)); // Reference Height (m), vertical center of the grid
        for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
            write_binary(out_file, static_cast<float>(100.0_r * turb_intensities[i_comp]));
        } // turbulence intensities (%)

        write_binary(out_file, static_cast<float>(grid.get_z_res())); // grid spacing in vertical direction, in m
        write_binary(out_file, static_cast<float>(grid.get_y_res())); // grid spacing in lateral direction, in m
        write_binary(out_file, static_cast<float>(spectral_grid.delta_time * u_hub)); // grid spacing in longitudinal direction, in m
        write_binary(out_file, static_cast<std::int32_t>(n_out_times / 2)); // half the number of points in alongwind direction
        write_binary(out_file, static_cast<float>(u_hub)); // the mean wind speed at hub height in m/s
        write_binary(out_file, static_cast<float>(0.0)); // the vertical length scale of the longitudinal component in m, not used
        write_binary(out_file, static_cast<float>(0.0)); // the lateral length scale of the longitudinal component in m, not used
        write_binary(out_file, static_cast<float>(0.0)); // the longitudinal length scale of the longitudinal component in m, not used

        // Mod: TurbSim only supported Int32 random seeds; extended to Int64. For Int64 seeds,
        // the field that is meaningless in the original state is used for the extension.
        // Note: for compatibility with legacy parsers (which read only the last 4 bytes as an Int32 seed),
        // to store the full entropy, the low 32 bits of the 64-bit seed are placed in the last 4 bytes,
        // and the high 32 bits in the first 4 bytes (previously unused field).
        const int64 random_seed = utils::as_int(inputs.runtime_options.rand_seed);
        const auto seed_u64 = static_cast<uint64_t>(random_seed);
        const auto low_32 = static_cast<uint32_t>(seed_u64 & 0xFFFFFFFF);
        const auto high_32 = static_cast<uint32_t>(seed_u64 >> 32);
        write_binary(out_file, static_cast<int32_t>(high_32));
        write_binary(out_file, static_cast<int32_t>(low_32));

        write_binary(out_file, static_cast<int32_t>(grid.get_num_z()));
        write_binary(out_file, static_cast<int32_t>(grid.get_num_y()));
        write_binary(out_file, static_cast<float>(0.0)); // the vertical length scale of the lateral component, not used
        write_binary(out_file, static_cast<float>(0.0)); // the lateral length scale of the lateral component, not used
        write_binary(out_file, static_cast<float>(0.0)); // the longitudinal length scale of the lateral component, not used
        write_binary(out_file, static_cast<float>(0.0)); // the vertical length scale of the vertical component, not used
        write_binary(out_file, static_cast<float>(0.0)); // the lateral length scale of the vertical component, not used
        write_binary(out_file, static_cast<float>(0.0)); // the longitudinal length scale of the vertical component, not used

        const std::int32_t n_reg_dof = wind_comps * n_reg_points;
        Eigen::Array<std::int16_t, Eigen::Dynamic, 1> temp_array(n_reg_dof);

        auto quantize = [](const real_t v) -> std::int16_t {
            const real_t clamped = std::clamp(v, -32768.0_r, 32767.0_r);
            return static_cast<std::int16_t>(std::lround(clamped));
        };

        auto normalize_vel = [=](const std::array<real_t, wind_comps> vels) {
            std::array<std::int16_t, wind_comps> normed_vels {};
            for (int i_comp = u_comp; i_comp < wind_comps; ++i_comp) {
                normed_vels[i_comp] = quantize(scaler[i_comp] * vels[i_comp] - offset[i_comp]);
            }
            return normed_vels;
        };

        for (int i_time = 0; i_time < spectral_grid.n_out_times; i_time++) {
            for (int i_reg_point = 0; i_reg_point < n_reg_points; i_reg_point++) {
                const std::array vels = {vel_ts(i_time, i_reg_point + u_comp * n_points),
                                         vel_ts(i_time, i_reg_point + v_comp * n_points),
                                         vel_ts(i_time, i_reg_point + w_comp * n_points)};
                const auto normed_vels = normalize_vel(vels);
                const int arr_offset = wind_comps * i_reg_point;
                std::memcpy(temp_array.data() + arr_offset, normed_vels.data(), sizeof(std::int16_t) * wind_comps);
            }
            write_binary(out_file, temp_array);
        }
        return {};
    }
}
#endif // VENTUSGEN_IO_OUTPUT_BLADED_WND_H
