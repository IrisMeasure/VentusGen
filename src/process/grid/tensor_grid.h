//
// Defines TensorGrid and make_tensor_grid for constructing tensor grids.

#ifndef VENTUSGEN_PROCESS_GRID_TENSOR_GRID_H
#define VENTUSGEN_PROCESS_GRID_TENSOR_GRID_H

#include "../core/aliases.h"
#include "spectral_grid.h"
#include "grid_topology.h"
#include "velocity_layout.h"

namespace ventusgen::grid {
    struct Aperiodic
    {
        bool x = false;
        bool y = true;
        bool z = true;
    };


    struct TensorGrid
    {
        int64 nx;
        int64 ny;
        int64 nz;

        real_t lx;
        real_t ly;
        real_t lz;

        real_t dx;
        real_t dy;
        real_t dz;

        VectorXr kxs;
        VectorXr kys;
        VectorXr kzs;

        bool aperiodic_x;
        bool aperiodic_y;
        bool aperiodic_z;

        int64 n_out_times;

        TensorGrid(const SpectralGrid &spec_grid, const GridTopology &grid, const real_t u_hub, const Aperiodic aperiodic):
        n_out_times(spec_grid.n_out_times), aperiodic_x(aperiodic.x), aperiodic_y(aperiodic.y), aperiodic_z(aperiodic.z)
        {
            nx = aperiodic.x ? spec_grid.n_times * 2 : spec_grid.n_times;
            dx = u_hub * spec_grid.delta_time;
            lx = static_cast<real_t>(nx) * dx;

            kxs = VectorXr(nx);
            const auto x_pos = static_cast<int64>(std::floor((nx - 1) / 2)) + 1;
            const auto x_neg = nx - x_pos;
            kxs.head(x_pos) = VectorXr::LinSpaced(x_pos, 0.0_r, static_cast<real_t>(x_pos - 1));
            kxs.tail(x_neg) = VectorXr::LinSpaced(x_neg, -static_cast<real_t>(x_neg), -1.0_r);
            kxs *= runtime::two_pi / lx;


            ny = aperiodic.y ? grid.get_num_y() * 2 : grid.get_num_y();
            dy = grid.get_y_res();
            ly = static_cast<real_t>(ny) * dy;

            kys = VectorXr(ny);
            const auto y_pos = static_cast<int64>(std::floor((ny - 1) / 2)) + 1;
            const auto y_neg = ny - y_pos;
            kys.head(y_pos) = VectorXr::LinSpaced(y_pos, 0.0_r, static_cast<real_t>(y_pos - 1));
            kys.tail(y_neg) = VectorXr::LinSpaced(y_neg, -static_cast<real_t>(y_neg), -1.0_r);
            kys *= runtime::two_pi / ly;


            nz = aperiodic.z ? grid.get_num_z() * 2 : grid.get_num_z();
            dz = grid.get_z_res();
            lz = static_cast<real_t>(nz) * dz;

            const auto z_pos = nz / 2 + 1;
            kzs = runtime::two_pi / lz * VectorXr::LinSpaced(z_pos, 0.0_r, static_cast<real_t>(z_pos - 1));
        }
    };

    inline TensorGrid make_tensor_grid(const InputParameters& inputs, const SpectralGrid &spec_grid, const GridTopology &grid, const VelocityLayout &velocity_layout)
    {
        const auto mann = inputs.mann_parameters;
        const auto aperiodic_x = utils::as_bool(mann.aperiodic_x);
        const auto aperiodic_y = utils::as_bool(mann.aperiodic_y);
        const auto aperiodic_z = utils::as_bool(mann.aperiodic_z);

        return TensorGrid{spec_grid, grid, velocity_layout.u_hub, {.x = aperiodic_x, .y = aperiodic_y, .z = aperiodic_z}};
    }


}

#endif // VENTUSGEN_PROCESS_GRID_TENSOR_GRID_H
