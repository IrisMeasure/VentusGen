//
// CohLookup: precomputes coherence lookup tables for regular, discrete, and regular/discrete point pairs; helpers: make_dis_related_lookup, make_dis_related_mat_lookup, set_iec, set_general, set_api.

#ifndef VENTUSGEN_PROCESS_COHERENCE_COH_LOOKUP_H
#define VENTUSGEN_PROCESS_COHERENCE_COH_LOOKUP_H

#include "base.h"
#include "../../core/aliases.h"
#include "../../core/enums.h"
#include "../grid/grid_topology.h"

namespace ventusgen::cpsd {

    struct CohLookup {
        int64 num_reg {};
        int64 num_dis {};
        int64 num_y {};
        int64 num_z {};

        CohModel coh_model {};

        // For IEC and General
        MatrixXr rr_dist{};
        MatrixXr dr_dist{};
        MatrixXr dd_dist{};

        // For General
        MatrixXr rr_dist_pow{};
        MatrixXr dr_dist_pow{};
        MatrixXr dd_dist_pow{};

        VectorXr rr_zm_pow{};
        MatrixXr dr_zm_pow{};
        MatrixXr dd_zm_pow{};

        // For API
        std::array<VectorXr, grid_dim> rr_abs_diff_pow_q {};
        std::array<MatrixXr, grid_dim> dr_abs_diff_pow_q {};
        std::array<MatrixXr, grid_dim> dd_abs_diff_pow_q {};

        std::array<VectorXr, grid_dim> rr_zij_coeffs {};
        std::array<MatrixXr, grid_dim> dr_zij_coeffs {};
        std::array<MatrixXr, grid_dim> dd_zij_coeffs {};

        CohLookup(const grid::GridTopology& grid, const CompCohCoeffs &coh_coeffs):
        num_reg(grid.get_num_points(PointType::regular)),
        num_dis(grid.get_num_points(PointType::discrete)),
        num_y(grid.get_num_y()), num_z(grid.get_num_z()),
        coh_model(coh_coeffs.coh_type)
        {
            switch (coh_coeffs.coh_type) {
            case CohModel::iec: {
                set_iec(grid);
                break;
            }
            case CohModel::general: {
                set_general(grid, coh_coeffs.coh_exp);
                break;
            }
            case CohModel::api: {
                set_api(grid);
                break;
            }
            case CohModel::none: {
                break;
            }
            }
        }

    private:

        static auto make_dis_related_lookup(const auto &coords_1, const auto &coords_2, const auto& func)
        {
            using PureType = std::remove_cvref_t<decltype(coords_1)>;
            PureType temp;
            const int64 size_1 = coords_1.size();
            const int64 size_2 = coords_2.size();
            temp.resize(size_1 * size_2);
            for (int64 c1 = 0; c1 < size_1; ++c1) {
                const real_t val_1 = coords_1(c1);
                for (int64 c2 = 0; c2 < size_2; ++c2) {
                    const real_t val_2 = coords_2(c2);
                    temp(c1 * size_2 + c2) = func(val_1, val_2);
                }
            }
            return temp;
        }

        static auto make_dis_related_mat_lookup(const auto &row, const auto &col, const auto& func)
        {
            MatrixXr temp;
            const int64 size_r = row.size();
            const int64 size_c = col.size();
            temp.resize(size_r, size_c);
            for (int64 ic = 0; ic < size_c; ++ic) {
                const real_t val_c = col(ic);
                for (int64 ir = 0; ir < size_r; ++ir) {
                    const real_t val_r = row(ir);
                    temp(ir, ic) = func(val_r, val_c);
                }
            }
            return temp;
        }

        void set_iec(const grid::GridTopology& grid)
        {
            const real_t y_res = grid.get_y_res();
            const real_t z_res = grid.get_z_res();

            // 1. Precompute unique Reg-Reg offset distances
            rr_dist.resize(num_y, num_z);
            for (int64 iz = 0; iz < num_z; ++iz) {
                const real_t dz = static_cast<real_t>(iz) * z_res;
                const real_t dz_sq = dz * dz;
                for (int64 iy = 0; iy < num_y; ++iy) {
                    const real_t dy = static_cast<real_t>(iy) * y_res;
                    const real_t d_sq = dy * dy + dz_sq;
                    rr_dist(iy, iz) = std::sqrt(d_sq);
                }
            }

            // 2. Precompute Discrete-Reg distances
            dr_dist.resize(num_dis, num_reg);
            for (int64 r = 0; r < num_reg; ++r) {
                const real_t yr = grid.get_reg_coord(y_coord, r);
                const real_t zr = grid.get_reg_coord(z_coord, r);
                for (int64 d = 0; d < num_dis; ++d) {
                    const real_t yd = grid.get_dis_coord(y_coord, d);
                    const real_t zd = grid.get_dis_coord(z_coord, d);
                    const real_t dy = yd - yr;
                    const real_t dz = zd - zr;
                    dr_dist(d, r) = std::sqrt(dy * dy + dz * dz);
                }
            }

            // 3. Precompute Discrete-Discrete distances
            dd_dist.resize(num_dis, num_dis);
            for (int64 d2 = 0; d2 < num_dis; ++d2) {
                dd_dist(d2, d2) = 0.0_r;
                for (int64 d1 = d2 + 1; d1 < num_dis; ++d1) {
                    const real_t dy = grid.get_dis_coord(y_coord, d1) - grid.get_dis_coord(y_coord, d2);
                    const real_t dz = grid.get_dis_coord(z_coord, d1) - grid.get_dis_coord(z_coord, d2);
                    dd_dist(d1, d2) = std::sqrt(dy * dy + dz * dz);
                }
            }
            dd_dist.triangularView<Eigen::Upper>() = dd_dist.transpose();
        }

        void set_general(const grid::GridTopology& grid, const real_t coh_exp)
        {
            set_iec(grid);
            const auto all_reg_z_coords = grid.get_all_reg_z_coords();
            const auto reg_z_coord_slice = grid.get_reg_z_coord_slice();
            const auto dis_z_coords = grid.get_dis_z_coords();

            rr_dist_pow = rr_dist.cwisePow(1 + coh_exp);
            dr_dist_pow = dr_dist.cwisePow(1 + coh_exp);
            dd_dist_pow = dd_dist.cwisePow(1 + coh_exp);

            auto average = [](const real_t val_1, const real_t val_2) { return 0.5_r * (val_1 + val_2); };

            const auto rr_zm = VectorXr::LinSpaced(2 * num_z - 1, reg_z_coord_slice.minCoeff(), reg_z_coord_slice.maxCoeff());
            const auto dr_zm = make_dis_related_mat_lookup(dis_z_coords, all_reg_z_coords, average);
            const auto dd_zm = make_dis_related_mat_lookup(dis_z_coords, dis_z_coords, average);

            rr_zm_pow = rr_zm.cwisePow(-coh_exp);
            dr_zm_pow = dr_zm.cwisePow(-coh_exp);
            dd_zm_pow = dd_zm.cwisePow(-coh_exp);
        }

        void set_api(const grid::GridTopology& grid)
        {
            const auto dis_y_coords =  grid.get_dis_y_coords();
            const auto all_reg_y_coords = grid.get_all_reg_y_coords();
            const auto reg_z_coord_slice = grid.get_reg_z_coord_slice();
            const auto dis_z_coords = grid.get_dis_z_coords();
            const auto all_reg_z_coords = grid.get_all_reg_z_coords();

            // api_Ak                            =    (C1 * C2 * f ^ r_k), k = 1, 2, 3 for xyz / uvw

            // C1      = abs_diff_pow_q          =    dist_k ^ q_k, dist_k = |xi - xj| for k = 1, and so on.
            // q_k                               =    [1.0, 1.0, 1.25]

            // C2      = zij_coeffs              =    alpha_k * ((zi / H) * (zj / H)) ^ (-p_k)
            // H       = the reference height    =    10    ( / 10  equivalent to  * 0.1 )
            // alpha_k                           =    [2.9, 45.0, 13.0]
            // p_k                               =    [0.2, 0.2, 0.25]

            // Note x/u is not used because of Taylor's frozen hypothesis
            // Only C1 and C2 are calculated in this function

            rr_abs_diff_pow_q[y_coord] = grid.get_reg_y_offset();
            rr_abs_diff_pow_q[z_coord] = grid.get_reg_z_offset().cwisePow(1.25_r);

            auto diff_abs     = [](const real_t val_1, const real_t val_2) { return std::abs(val_1 - val_2); };
            auto diff_pow_5_4 = [](const real_t val_1, const real_t val_2) { return pow_comp<5, 4>(std::abs(val_1 - val_2)); };

            // row = n_dis * n_reg
            dr_abs_diff_pow_q[y_coord] = make_dis_related_mat_lookup(dis_y_coords, all_reg_y_coords, diff_abs);
            dr_abs_diff_pow_q[z_coord] = make_dis_related_mat_lookup(dis_z_coords, all_reg_z_coords, diff_pow_5_4);

            // row = n_dis * n_dis
            dd_abs_diff_pow_q[y_coord] = make_dis_related_mat_lookup(dis_y_coords, dis_y_coords, diff_abs);
            dd_abs_diff_pow_q[z_coord] = make_dis_related_mat_lookup(dis_z_coords, dis_z_coords, diff_pow_5_4);


            const VectorXr reg_z_coord_slice_01 = 0.1_r * reg_z_coord_slice;
            const VectorXr rr_zij_v = reg_z_coord_slice_01.cwisePow(-0.2_r);
            const VectorXr rr_zij_w = reg_z_coord_slice_01.cwiseSqrt().cwiseSqrt().cwiseInverse();
            rr_zij_coeffs[y_coord].noalias() = 45.0_r * (rr_zij_v * rr_zij_v.transpose()).reshaped();  // row = nz * nz
            rr_zij_coeffs[z_coord].noalias() = 13.0_r * (rr_zij_w * rr_zij_w.transpose()).reshaped();  // row = nz * nz

            auto handle_zij_v = [] (const real_t val_1, const real_t val_2) { return 45.0_r * std::pow((0.01_r * val_1 * val_2), -0.2_r);};
            auto handle_zij_w = [] (const real_t val_1, const real_t val_2) { return 13.0_r * std::sqrt(std::sqrt(100.0_r / (val_1 * val_2)));};

            // row = n_dis * n_reg
            dr_zij_coeffs[y_coord] = make_dis_related_mat_lookup(dis_z_coords, all_reg_z_coords, handle_zij_v);
            dr_zij_coeffs[z_coord] = make_dis_related_mat_lookup(dis_z_coords, all_reg_z_coords, handle_zij_w);

            // row = n_dis * n_dis
            dd_zij_coeffs[y_coord] = make_dis_related_mat_lookup(dis_z_coords, dis_z_coords, handle_zij_v);
            dd_zij_coeffs[z_coord] = make_dis_related_mat_lookup(dis_z_coords, dis_z_coords, handle_zij_w);
        }
    };
}

#endif // VENTUSGEN_PROCESS_COHERENCE_COH_LOOKUP_H
