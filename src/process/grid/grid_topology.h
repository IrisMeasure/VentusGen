#ifndef VENTUSGEN_PROCESS_GRID_GRID_TOPOLOGY_H
#define VENTUSGEN_PROCESS_GRID_GRID_TOPOLOGY_H

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../core/enums.h"
#include "../../core/utils.h"
#include "../../result/result.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::grid {

    struct AxisProp
    {
        real_t origin {};
        real_t end {};
        int64 num {};
    };

    struct PointCount
    {
        int64 regular{};
        int64 unique_hub{};
        // "tower" is the number of *simulated* tower points.  It may
        // include one hidden, non-exported point that TurbSim creates for even
        // NumGrid_Y when there are no normal tower points (see the switch and
        // the long comment above make_tower_grid()).
        int64 tower{};
        // Number of tower points that are visible in .bts/.twr output.  This is
        // always <= tower; the hidden point, when present, is at the end of the
        // tower range and contributes only to RNG/coherence/scaling.
        int64 tower_output{};
        int64 unique_user{};
    };

    class GridTopology
    {
    private:
        // === core point-cloud data ===
        // Strict column order: [Regular(N)] -> [UniqueHub(H)] -> [Tower(T)] -> [UniqueUser(U)]
        Matrix2Xr points{};

        // === topology counts (they implicitly define the slice boundaries of all_points) ===
        int64 num_regular{}; // N. Regular range: [0, N)
        int64 num_unique_hub{}; // H (0 or 1). Hub range: [N, N+H)
        int64 num_tower{}; // T. Tower range: [N+H, N+H+T), including the hidden point
        int64 num_tower_output{}; // visible tower points (first num_tower_output columns of the tower block)
        int64 num_unique_user{}; // U. User range: [N+H+T, N+H+T+U)

        real_t y_origin{};
        real_t y_end{};
        int64 ny{};
        real_t z_origin{};
        real_t z_end{};
        int64 nz{};

        // === global column mapping ===
        // Size equals the number of raw user points in the input.
        // Each entry is the absolute column index of that raw user point in all_points.
        // If a user point coincides with a Reg/Hub/Tower point, it stores that point column;
        // otherwise it stores the column of the point inside the User block.
        int64 hub_global_idx{-1};
        std::vector<int64> original_user_global_idx{};
        // Column index of the hub point in all_points (regardless of whether it coincides with the regular grid)

    public:

        GridTopology(Matrix2Xr &&points, const PointCount& p_count, const AxisProp y_prop, const AxisProp z_prop, const int64 hub_global_idx, std::vector<int64> &&user_global_idx):
        points(std::move(points)),
        num_regular(p_count.regular),
        num_unique_hub(p_count.unique_hub),
        num_tower(p_count.tower),
        num_tower_output(p_count.tower_output),
        num_unique_user(p_count.unique_user),
        y_origin(y_prop.origin),
        y_end(y_prop.end),
        ny(y_prop.num),
        z_origin(z_prop.origin),
        z_end(z_prop.end),
        nz(z_prop.num),
        hub_global_idx(hub_global_idx),
        original_user_global_idx(std::move(user_global_idx))
        {
        }

        [[nodiscard]] int64 get_num_points(const PointType pt = PointType::all) const
        {
            switch (pt) {
            case PointType::all:
                return points.cols();
            case PointType::regular:
                return num_regular;
            case PointType::discrete:
                return num_unique_hub + num_tower + num_unique_user;
            case PointType::unique_hub:
                return num_unique_hub;
            case PointType::tower:
                return num_tower;
            case PointType::tower_output:
                return num_tower_output;
            case PointType::unique_user:
                return num_unique_user;
            }
            return points.cols();
        }

        [[nodiscard]] auto get_points(const PointType pt = PointType::all) const
        {
            switch (pt) {
            case PointType::all:
                return points.leftCols(points.cols());
            case PointType::regular:
                return points.leftCols(num_regular);
            case PointType::discrete:
                return points.rightCols(num_unique_hub + num_tower + num_unique_user);
            case PointType::unique_hub:
                return points.middleCols(num_regular, num_unique_hub);
            case PointType::tower:
                return points.middleCols(num_regular + num_unique_hub, num_tower);
            case PointType::tower_output:
                return points.middleCols(num_regular + num_unique_hub, num_tower_output);
            case PointType::unique_user:
                return points.rightCols(num_unique_user);
            }
            return points.leftCols(points.cols());
        }

        [[nodiscard]] int64 get_num_z() const { return nz; }
        [[nodiscard]] int64 get_num_y() const { return ny; }
        [[nodiscard]] VectorXr get_reg_y_coord_slice() const { return VectorXr::LinSpaced(ny, y_origin, y_end); }
        [[nodiscard]] VectorXr get_reg_z_coord_slice() const { return VectorXr::LinSpaced(nz, z_origin, z_end); }
        [[nodiscard]] real_t get_y_res() const { return ny > 1 ? (y_end - y_origin) / static_cast<real_t>(ny - 1) : 0.0;  }
        [[nodiscard]] real_t get_z_res() const { return nz > 1 ? (z_end - z_origin) / static_cast<real_t>(nz - 1) : 0.0; }
        [[nodiscard]] VectorXr get_reg_y_offset() const { return VectorXr::LinSpaced(ny, 0.0_r, y_end - y_origin); }
        [[nodiscard]] VectorXr get_reg_z_offset() const { return VectorXr::LinSpaced(nz, 0.0_r, z_end - z_origin); }

        [[nodiscard]] auto get_reg_coord(const int comp, const int64 reg_idx) const { return points(comp, reg_idx); }
        [[nodiscard]] auto get_dis_coord(const int comp, const int64 dis_idx) const { return points(comp, num_regular + dis_idx); }

        // Convention: every vector given by coordinates is a column vector
        [[nodiscard]] VectorXr get_all_reg_y_coords() const { return get_points(PointType::regular).row(y_coord).transpose(); }
        [[nodiscard]] VectorXr get_all_reg_z_coords() const { return get_points(PointType::regular).row(z_coord).transpose(); }
        [[nodiscard]] VectorXr get_dis_y_coords() const { return get_points(PointType::discrete).row(y_coord).transpose(); }
        [[nodiscard]] VectorXr get_dis_z_coords() const { return get_points(PointType::discrete).row(z_coord).transpose(); }
        [[nodiscard]] VectorXr get_y_coords() const { return get_points(PointType::all).row(y_coord).transpose(); }
        [[nodiscard]] VectorXr get_z_coords() const { return get_points(PointType::all).row(z_coord).transpose(); }

        [[nodiscard]] bool has_hub_point() const { return hub_global_idx >= 0; }
        [[nodiscard]] int64 get_hub_global_idx() const { return hub_global_idx; }
        [[nodiscard]] const std::vector<int64>& get_original_user_global_idx() const { return original_user_global_idx; }

        [[nodiscard]] auto get_y_side_length() const { return y_end - y_origin; }
        [[nodiscard]] auto get_z_side_length() const { return z_end - z_origin; }
        [[nodiscard]] auto get_z_top() const { return z_end; }
        [[nodiscard]] auto get_z_bottom() const { return z_origin; }
    };

    // ========================================================================
    // TurbSim de-facto compatibility: even-NumGrid_Y hidden tower point
    // ------------------------------------------------------------------------
    // TurbSim's CreateGrid() (turbsim/src/TSsubs.f90:1320-1363) does this:
    //
    //   NTwrPts  = INT((Zbottom - Tolerance)/GridRes_Z);
    //   NTwrIndx = NTwrPts + 1;
    //   IF (NTwrPts < 1) THEN
    //      warn; AddTower=.FALSE.; NTwrPts=0; NTwrIndx=0;   ! output disabled
    //   ENDIF
    //   IF (ExtraTwrPT) NTwrPts = NTwrPts + 1;             ! even ny only
    //   NPoints = user + regular + NTwrPts;                ! includes it
    //
    // The tower fill loop is inside IF (AddTower), so it is skipped.  The extra
    // slot is nevertheless allocated as part of p_grid%Y/Z, and NWTC AllocAry
    // zero-fills real arrays after ALLOCATE (Ary = 0.0_SiKi / 0.0_R8Ki).  The
    // result is a ghost point at (y=0, z=0) that affects the RNG stream,
    // coherence matrix and scaling, but is never exported: the BTS/.twr writers
    // use NTwrIndx=0 for the tower block.
    //
    // VentusGen must reproduce this point to match TurbSim's point layout for the
    // affected cases (even NumGrid_Y, WrADTWR=true, no base tower points).
    // The behaviour is intentionally isolated in the single switch below and
    // in the `if constexpr` block inside make_tower_grid():
    //   * set EnableTurbSimEvenNyHiddenTowerPoint = false to disable it;
    //   * or comment out the whole `if constexpr (...)` block.
    // ========================================================================
    inline constexpr bool EnableTurbSimEvenNyHiddenTowerPoint = true;

    struct TowerGrid
    {
        Matrix2Xr points{};  // simulated tower points: visible first, hidden last
        int64 num_output{};  // first num_output columns are visible/exported
    };

    inline TowerGrid make_tower_grid(const bool add_tower, const real_t bottom, const real_t z_res, const int64 num_y)
    {
        if (!add_tower) { return {}; }

        const bool has_extra_tower_point = num_y % 2 == 0;
        const real_t tower_height = bottom - runtime::ground_tol;
        const auto num_base_tower_points = static_cast<int64>(tower_height / z_res);

        // TurbSim de-facto hidden point.  See the banner comment above.
        if constexpr (EnableTurbSimEvenNyHiddenTowerPoint) {
            if (num_base_tower_points == 0 && has_extra_tower_point) {
                Matrix2Xr hidden(grid_dim, 1);
                hidden.row(y_coord).setZero();
                hidden.row(z_coord).setZero(); // NWTC AllocAry zero-fills Y/Z
                return {std::move(hidden), 0}; // simulated, not exported
            }
        }

        if (num_base_tower_points == 0) { return {}; }
        const auto num_tower_points = num_base_tower_points + has_extra_tower_point;

        Matrix2Xr tower_grid(grid_dim, num_tower_points);
        tower_grid.row(y_coord).setZero(); // y = 0
        tower_grid.row(z_coord) = RowVectorXr::LinSpaced(num_base_tower_points + 1,
                                                         bottom - z_res * static_cast<real_t>(num_base_tower_points),
                                                         bottom).head(num_tower_points).reverse();
        return {std::move(tower_grid), num_tower_points};
    }

    inline Matrix2Xr make_hub_point(const real_t z_hub, const VectorXr& zs, const int64 num_y)
    {
        if (num_y % 2 == 0) {
            Matrix2Xr hub_point(grid_dim, 1);
            hub_point << 0.0_r, z_hub;
            return hub_point;
        }
        if (((zs.array() - z_hub).abs() > runtime::grid_point_tol).all()) {
            Matrix2Xr hub_point(grid_dim, 1);
            hub_point << 0.0_r, z_hub;
            return hub_point;
        }
        return Matrix2Xr{};
    }

    inline Matrix2Xr make_user_points(const InputParameters& inputs)
    {
        return Matrix2Xr{};
        // const auto& met = inputs.meteorological_boundary_conditions;
        // if (utils::as_string(met.turb_model, utils::TextCase::upper) != "TIMESR") { return Matrix2Xr{}; }
        //
        // const auto& ts_params = inputs.user_time_series_parameters;
        // const auto num_user_points = utils::as_int(ts_params.n_points);
        // Matrix2Xr user_points(grid_dim, num_user_points);
        // const auto point_yi = utils::as_array(ts_params.point_yi);
        // const auto point_zi = utils::as_array(ts_params.point_zi);
        // for (auto j = 0; j < num_user_points; ++j) {
        //     user_points(y_coord, j) = static_cast<real_t>(point_yi[j]); // y
        //     user_points(z_coord, j) = static_cast<real_t>(point_zi[j]); // z
        // }
        // return user_points;
    }

    // O(1) lookup of a 1D regular-grid index
    inline int64 find_1d_grid_index(const VectorXr& coords, const real_t origin, const real_t res, const real_t val, const real_t tol)
    {
        if (coords.size() <= 0) return -1;

        // O(1) inverse index computation
        const auto idx = static_cast<int64>(std::round((val - origin) / res));

        // bounds check
        if (idx < 0 || idx >= coords.size()) return -1;
        if (std::abs(coords(idx) - val) <= tol) { return idx; }
        return -1;
    }

    // Tower lookup (y is always 0, so only z has to match)
    inline int64 find_tower_index(const Matrix2Xr& tower_points, const real_t val_z, const real_t tol)
    {
        if (tower_points.cols() == 0) return -1;

        // simple linear search, because T is tiny (usually < 50)
        for (int64 i = 0; i < tower_points.cols(); ++i) { if (std::abs(tower_points(z_coord, i) - val_z) <= tol) return i; }
        return -1;
    }



    inline GridTopology make_grid(const InputParameters& inputs)
    {

        constexpr real_t tol = runtime::grid_point_tol;

        const auto& model = inputs.turbine_model_specifications;
        const auto& runtime = inputs.runtime_options;

        const auto grid_width = utils::as_real(model.grid_width);
        const auto grid_height = utils::as_real(model.grid_height);
        const auto z_hub = utils::as_real(model.hub_ht);
        const auto num_y = utils::as_int(model.num_grid_y);
        const auto num_z = utils::as_int(model.num_grid_z);
        // todo: num_y or num_z == 1 would be a problem.
        const real_t y_res = grid_width / static_cast<real_t>(num_y - 1);
        const real_t rotor_diameter = std::min(grid_width, grid_height);
        // TurbSim keeps GridRes_Z = GridHeight/(NumGrid_Z-1), clamps the bottom
        // to Tolerance, then recomputes the actual top as bottom+GridHeight
        // (TSsubs.f90:1311-1317 and TS_FileIO.f90:4870-4872).
        const real_t z_res = grid_height / static_cast<real_t>(num_z - 1);
        const real_t nominal_top = z_hub + 0.5_r * rotor_diameter;
        const real_t bottom = std::max(nominal_top - z_res * static_cast<real_t>(num_z - 1), runtime::ground_tol);
        const real_t top = bottom + z_res * static_cast<real_t>(num_z - 1);
        const real_t left = -0.5_r * grid_width;
        const real_t right = 0.5_r * grid_width;

        const auto y_coords = VectorXr::LinSpaced(num_y, left, right);
        const auto z_coords = VectorXr::LinSpaced(num_z, bottom, top);

        // The hub point is always added (the `AddHubPoint` key was removed); see
        // RuntimeContext::add_hub_point for the rationale.
        constexpr bool add_hub_point = true;
        const auto hub_pt = add_hub_point? make_hub_point(z_hub, z_coords, num_y) : Matrix2Xr{};

        const auto tower = make_tower_grid(utils::as_bool(runtime.wr_adtwr), bottom, z_res, num_y);
        const auto& tower_pts = tower.points;
        const auto raw_user_pts = make_user_points(inputs);
        const int64 num_yz = num_y * num_z;
        const int64 num_hub = hub_pt.cols();
        // num_tower counts all *simulated* tower points (including the
        // hidden even-ny point); num_tower_output is the visible/exported
        // subset.  Writers must use PointType::tower_output.
        const int64 num_tower = tower_pts.cols();
        const int64 num_tower_output = tower.num_output;


        std::vector<int64> unique_user_indices {};
        std::vector<int64> original_user_global_idx {};

        // for (int64 i = 0; i < raw_user_pts.cols(); ++i) {
        //     const real_t uy = raw_user_pts(y_coord, i);
        //     const real_t uz = raw_user_pts(z_coord, i);
        //     int64 global_idx = -1;
        //     // 2.1 check whether it coincides with Regular (O(1) inverse index)
        //     auto y_idx = find_1d_grid_index(y_coords, left, y_res, uy, tol);
        //     if (y_idx != -1) {
        //         auto z_idx = find_1d_grid_index(z_coords, bottom, z_res, uz, tol);
        //         if (z_idx != -1) {
        //             global_idx = z_idx * num_y + y_idx; // map into the Regular block
        //         }
        //     }
        //     // 2.2 check whether it coincides with Hub
        //     if (global_idx == -1 && num_hub > 0) {
        //         if (std::abs(hub_pt(y_coord, 0) - uy) <= tol && std::abs(hub_pt(z_coord, 0) - uz) <= tol) {
        //             global_idx = num_yz; // Hub follows Regular immediately
        //         }
        //     }
        //     // 2.3 check whether it coincides with Tower
        //     if (global_idx == -1 && num_tower > 0) {
        //         if (std::abs(uy) <= tol) {
        //             auto t_idx = find_tower_index(tower_pts, uz, tol); // returns the column index
        //             if (t_idx != -1) {
        //                 global_idx = num_yz + num_hub + t_idx; // map into the Tower block
        //             }
        //         }
        //     }
        //     // 2.4 record the result
        //     original_user_global_idx.push_back(global_idx);
        //     if (global_idx == -1) { unique_user_indices.push_back(i); }
        // }

        // --- 3. determine the global column index of the hub point ---
        int64 hub_global_idx = -1;
        if (num_hub > 0) { hub_global_idx = num_yz; }
        else {
            // Hub coincides with Regular; compute its column in O(1)
            const auto y_idx = find_1d_grid_index(y_coords, left, y_res, 0.0_r, tol);
            const auto z_idx = find_1d_grid_index(z_coords, bottom, z_res, z_hub, tol);
            if (y_idx != -1 && z_idx != -1) { hub_global_idx = z_idx * num_y + y_idx; }
            // todo: investigate why hub_global_idx can end up as -1
            else { hub_global_idx = -1; }
        }

        // --- 4. collect the distinct user points and assemble the final topology ---
        const auto num_user = static_cast<int64>(unique_user_indices.size());
        const int64 num_total = num_yz + num_hub + num_tower + num_user;

        PointCount count {.regular = num_yz, .unique_hub = num_hub, .tower = num_tower,
                          .tower_output = num_tower_output, .unique_user = num_user};
        AxisProp y_prop {.origin=left, .end=right, .num=num_y};
        AxisProp z_prop {.origin=bottom, .end=top, .num=num_z};

        // collect the user points that do not coincide with anything else
        Matrix2Xr user_points(grid_dim, num_user);
        for (int64 i = 0; i < num_user; ++i) {
            user_points.col(i) = raw_user_pts.col(unique_user_indices[i]);
            original_user_global_idx[unique_user_indices[i]] = num_yz + num_hub + num_tower + i;
        }

        // --- 5. assemble all_points (strictly in the agreed order) ---
        Matrix2Xr points(grid_dim, num_total);
        // Regular grid points (num_yz columns)
        points.row(y_coord).head(num_yz) = y_coords.replicate(1, num_z).reshaped().transpose();
        points.row(z_coord).head(num_yz) = z_coords.transpose().replicate(num_y, 1).reshaped().transpose();

        int64 current_col = num_yz; // column offset

        if (num_hub > 0) {
            // hub_pt is a 2x1 column vector; assign it directly to column current_col of topo.points
            points.col(current_col) = hub_pt;
            current_col += num_hub;
        }
        if (num_tower > 0) {
            // tower_pts is 2 x num_tower; assign it to the contiguous block starting at current_col
            points.middleCols(current_col, num_tower) = tower_pts;
            current_col += num_tower;
        }
        if (num_user > 0) { points.middleCols(current_col, num_user) = user_points; }

        return {std::move(points), count, y_prop, z_prop, hub_global_idx, std::move(original_user_global_idx)};
    }

    // Model-specific grid constraints that can only be evaluated *after* the
    // grid is built (the validation stage runs before any grid exists).
    //
    // The Mann tensor path simulates only the regular lattice.  Extra discrete
    // points (a "unique hub" point, tower points) have no time-series columns
    // in the tensor result, so the field writers would read past the end of
    // vel_ts.  Reject those decks with a fatal error before the simulation.
    [[nodiscard]] inline Status check_mann_grid_constraints(const InputParameters& inputs, const GridTopology& grid)
    {
        const auto& met = inputs.meteorological_boundary_conditions;
        if (utils::as_string(met.turb_model) != "mann") { return {Severity::ok, {}}; }

        if (grid.get_num_points(PointType::unique_hub) > 0) {
            return {Severity::fatal,
                "[TurbModel] == \"MANN\"; the Mann model requires the hub point to lie on the regular grid, "
                "but no regular grid point coincides with (HubHt, y = 0). Adjust [HubHt], [GridHeight] or "
                "[NumGrid_Z] so that HubHt falls on a grid point."};
        }
        if (grid.get_num_points(PointType::tower) > 0) {
            // A valid MANN deck has an odd NumGrid_Y (an even value always
            // inserts a unique hub point and fails the check above), so
            // make_tower_grid cannot add the TurbSim even-Ny hidden point here:
            // every counted tower point is a real point that needs a column.
            return {Severity::fatal,
                "[TurbModel] == \"MANN\"; the Mann model only supports the regular grid and does not "
                "support extra tower points, but the grid has tower points below its bottom (WrADTWR = true). "
                "Set [WrADTWR] = false, or lower [HubHt]/[GridHeight] so that no tower point is added."};
        }
        return {Severity::ok, {}};
    }
}

#endif // VENTUSGEN_PROCESS_GRID_GRID_TOPOLOGY_H
