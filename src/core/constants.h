// Most (but not all) constants used in the program.

#ifndef VENTUSGEN_CORE_CONSTANTS_H
#define VENTUSGEN_CORE_CONSTANTS_H

#include <array>
#include <limits>
#include <numbers>
#include <string_view>

#include "aliases.h"

namespace ventusgen {
    inline constexpr int wind_comps = 3;
    inline constexpr char comp_char[wind_comps] = {'u', 'v', 'w'};
    inline constexpr int u_comp = 0;
    inline constexpr int v_comp = 1;
    inline constexpr int w_comp = 2;
    inline constexpr int time_idx = 0;
    inline constexpr int y_coord = 0;
    inline constexpr int z_coord = 1;
    inline constexpr int grid_dim = 2;

    inline constexpr int dc_idx = 0;

    inline constexpr int supported_output_formats = 9;
    inline constexpr int general_profile_cols = 3;
    inline constexpr int usrinp_cols = 4;

    inline constexpr std::string_view dflt = "DEFAULT";
    inline constexpr std::string_view dflt_lower = "default";

    inline constexpr std::array classed_etm = {"1ETM", "2ETM", "3ETM"};
    inline constexpr std::array classed_ewm = {"1EWM1", "2EWM1", "3EWM1", "1EWM50", "2EWM50", "3EWM50"};
    inline constexpr std::array supported_wind_types = {"NTM", "1ETM", "2ETM", "3ETM", "EWM", "1EWM1", "2EWM1", "3EWM1", "1EWM50", "2EWM50", "3EWM50"};

    inline constexpr std::array turb_classes = {"A+", "A", "B", "C"};

    // exponent truncation tolerance
    inline constexpr real_t exp_tol = std::is_same_v<real_t, float> ? -88.0_r : -709.0_r;

    // Order of the deterministic composite Gauss-Legendre rule used by the
    // Mann sinc correction (see process/tensor/mann_sinc_quadrature.h).
    inline constexpr int n_mann_sinc_gl = 8;

    // Default input file names, searched in this order when no argument is given.
    inline constexpr std::array<std::string_view, 4> default_input_files = {"VentusGen.toml", "TurbSim.toml", "VentusGen.inp", "TurbSim.inp"};

#ifdef _WIN32
    constexpr auto newline = "\r\n";
#else
    constexpr auto newline = "\n";
#endif

    namespace fp64 {
        inline constexpr double qnan = std::numeric_limits<double>::quiet_NaN();

#ifdef __FAST_MATH__
        inline constexpr double pos_inf = std::numeric_limits<double>::max();
        inline constexpr double neg_inf = std::numeric_limits<double>::lowest();
#else
        inline constexpr double pos_inf = std::numeric_limits<double>::infinity();
        inline constexpr double neg_inf = -std::numeric_limits<double>::infinity();
#endif

        inline constexpr double atol = 1.4901161193847656e-8;
        inline constexpr double pi = std::numbers::pi_v<double>;
        inline constexpr double two_pi = 2.0 * pi;
        inline constexpr double r2d = 180.0 / pi;
        inline constexpr double d2r = pi / 180.0;
    }

    namespace runtime {
        inline constexpr real_t qnan = std::numeric_limits<real_t>::quiet_NaN();

#ifdef __FAST_MATH__
        inline constexpr real_t pos_inf = std::numeric_limits<real_t>::max();
        inline constexpr real_t neg_inf = std::numeric_limits<real_t>::lowest();
#else
        inline constexpr real_t pos_inf = std::numeric_limits<real_t>::infinity();
        inline constexpr real_t neg_inf = -std::numeric_limits<real_t>::infinity();
#endif
        inline constexpr real_t normal_min = std::numeric_limits<real_t>::min();
        inline constexpr real_t normal_max = std::numeric_limits<real_t>::max();
        // absolute tolerance
        inline constexpr real_t atol = std::is_same_v<real_t, float>
                                           ? static_cast<real_t>(3.4526698303324393e-4)
                                           : static_cast<real_t>(1.4901161193847656e-8);
        inline constexpr real_t pi = std::numbers::pi_v<real_t>;
        inline constexpr real_t two_pi = 2.0 * pi;
        inline constexpr real_t inv_pi = std::numbers::inv_pi_v<real_t>;
        inline constexpr real_t inv_two_pi = 1.0 / two_pi;
        inline constexpr real_t inv_two_pi_sq = 1.0 / (two_pi * two_pi);
        inline constexpr real_t r2d = 180.0 / pi;
        inline constexpr real_t d2r = pi / 180.0;
        inline constexpr real_t sqrt2 = std::numbers::sqrt2_v<real_t>;
        inline constexpr real_t inv_sqrt2 = 1.0_r / sqrt2;

        inline constexpr real_t omega = 7.292116e-05;    // Angular speed of rotation of the earth (rad/s)

        inline constexpr real_t default_latitude = 45.0;
        inline constexpr real_t default_cohexp = 0.0;
        inline constexpr real_t unused = qnan;

        inline constexpr real_t default_etm_c = 2.0;
        inline constexpr real_t ground_tol = 1e-4;
        // Tolerance for treating a requested point (for example the hub) as
        // coincident with a regular grid point.  make_grid() clamps the grid
        // bottom to ground_tol, so a nominal bottom at or below ground moves
        // the lattice by up to ground_tol; 2 * ground_tol (= 2e-4 m) covers
        // that shift plus float round-off at wind-turbine heights.  It is
        // deliberately independent of atol / USE_DOUBLE: the double atol
        // (sqrt(eps) = 1.49e-8) is far below the geometric clamp, while
        // 2e-4 m is still orders of magnitude below any realistic z spacing.
        inline constexpr real_t grid_point_tol = 2.0_r * ground_tol;
    }
}

#endif // VENTUSGEN_CORE_CONSTANTS_H
