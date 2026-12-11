// Interpolation utilities for linear, bilinear, and wrapped linear interpolation.
// Provides linear_interpolate, bilinear_interpolate_extrap, and wrapped_linear_interpolate.

#ifndef VENTUSGEN_INTERPOLATION_H
#define VENTUSGEN_INTERPOLATION_H

#include <algorithm>
#include <cassert>
#include <ranges>

#include "../core/aliases.h"
#include "../core/concepts.h"
#include "../core/enums.h"

namespace ventusgen::math::interpolation {

    template <FloatingPoint FP, FloatingBinarySearchable Domain, FloatingRandomAccessRange Codomain>
    inline auto linear_interpolate(FP x, const Domain& x_array, const Codomain& val_array)
    {
        assert(!std::ranges::empty(x_array) && std::ranges::size(x_array) == std::ranges::size(val_array));
        auto x_first = std::ranges::data(x_array);
        auto x_last = x_first + std::ranges::size(x_array);
        auto v_first = std::ranges::data(val_array);
        auto v_last = v_first + std::ranges::size(val_array);

        if (x <= *x_first) return *v_first;
        if (x >= *(x_last - 1)) return *(v_last - 1);
        auto it = std::ranges::lower_bound(x_first, x_last, x);
        const auto idx = std::ranges::distance(x_first, it);
        const auto x0 = x_first[idx - 1];
        const auto x1 = x_first[idx];
        const auto val0 = v_first[idx - 1];
        const auto val1 = v_first[idx];

        assert(x0 < x1);
        const auto t = (x - x0) / (x1 - x0);
        return val0 + t * (val1 - val0);
    }

    // ============================================================================
    // Overload 2: for ArrayLike x (batch interpolation)
    // ============================================================================
    template <ArrayLike ArrayIn, FloatingBinarySearchable Domain, FloatingRandomAccessRange Codomain>
    VectorXr linear_interpolate(const ArrayIn& x_values, const Domain& x_array, const Codomain& val_array)
    {
        using domain_value_type = std::ranges::range_value_t<Domain>;

        // Get the size of the input array
        const auto n = std::ranges::size(x_values);
        VectorXr results(static_cast<Eigen::Index>(n));
        for (std::size_t i = 0; i < n; ++i) {
            results(static_cast<Eigen::Index>(i)) = linear_interpolate(
                static_cast<domain_value_type>(x_values[i]),
                x_array,
                val_array
            );
        }

        return results;
    }

    // todo: consider adding continuity constraints
    template <FloatingPoint FP, FloatingBinarySearchable Domain, FloatingRandomAccessRange Codomain>
    inline auto bilinear_interpolate_extrap(FP x, FP y,
                                            const Domain& x_array,
                                            const Domain& y_array,
                                            const Codomain& val_array,
                                            const Major major = Major::col)
    {
        // Basic checks: arrays are non-empty and sizes match
        assert(!std::ranges::empty(x_array));
        assert(!std::ranges::empty(y_array));
        assert(std::ranges::size(val_array) == std::ranges::size(x_array) * std::ranges::size(y_array));

        // Get pointers
        auto x_first = std::ranges::data(x_array);
        auto x_last = x_first + std::ranges::size(x_array);
        auto y_first = std::ranges::data(y_array);
        auto y_last = y_first + std::ranges::size(y_array);

        const auto nx = std::ranges::size(x_array);
        const auto ny = std::ranges::size(y_array);

        // Ensure each dimension has at least 2 points for linear interpolation/extrapolation
        assert(nx >= 2);
        assert(ny >= 2);
        assert(std::ranges::size(val_array) == nx * ny);

        // ---- x direction: find the enclosing interval (extrapolation allowed) ----
        auto ptr_x = std::lower_bound(x_first, x_last, x);
        std::size_t ix_low, ix_high;
        if (ptr_x == x_first) {
            // x is on the left side or equal to the minimum point
            ix_low = 0;
            ix_high = 1; // Extrapolate using the leftmost interval
        }
        else if (ptr_x == x_last) {
            // x is on the right side or equal to the maximum point
            ix_low = nx - 2;
            ix_high = nx - 1; // Extrapolate using the rightmost interval
        }
        else {
            auto idx = std::ranges::distance(x_first, ptr_x);
            ix_low = static_cast<std::size_t>(idx) - 1;
            ix_high = static_cast<std::size_t>(idx);
        }

        // ---- y direction: find the enclosing interval (extrapolation allowed) ----
        auto it_y = std::lower_bound(y_first, y_last, y);
        std::size_t iy_low, iy_high;
        if (it_y == y_first) {
            iy_low = 0;
            iy_high = 1;
        }
        else if (it_y == y_last) {
            iy_low = ny - 2;
            iy_high = ny - 1;
        }
        else {
            auto idy = std::ranges::distance(y_first, it_y);
            iy_low = static_cast<std::size_t>(idy) - 1;
            iy_high = static_cast<std::size_t>(idy);
        }

        // Interval endpoint coordinates
        const FP x0 = x_first[ix_low];
        const FP x1 = x_first[ix_high];
        const FP y0 = y_first[iy_low];
        const FP y1 = y_first[iy_high];

        // Normalized coordinates (allow <0 or >1 for extrapolation)
        assert(x0 < x1);
        assert(y0 < y1);
        const FP t_x = (x - x0) / (x1 - x0);
        const FP t_y = (y - y0) / (y1 - y0);

        // Values at the four corner points
        // Treat val_array as 2D, first dimension corresponds to x, second dimension corresponds to y

        auto val_first = std::ranges::data(val_array);
        using ElemType = std::remove_cvref_t<decltype(*val_first)>;
        ElemType v00, v01, v10, v11;

        switch (major) {
        case Major::col: {
            v00 = *(val_first + ix_low + iy_low * nx);
            v01 = *(val_first + ix_low + iy_high * nx);
            v10 = *(val_first + ix_high + iy_low * nx);
            v11 = *(val_first + ix_high + iy_high * nx);
            break;
        }
        case Major::row: {
            v00 = *(val_first + ix_low * ny + iy_low);
            v01 = *(val_first + ix_low * ny + iy_high);
            v10 = *(val_first + ix_high * ny + iy_low);
            v11 = *(val_first + ix_high * ny + iy_high);
            break;
        }
        }

        return (1.0 - t_x) * (1.0 - t_y) * v00 +
            t_x * (1.0 - t_y) * v10 +
            (1.0 - t_x) * t_y * v01 +
            t_x * t_y * v11;
    }

    template <ArrayLike T, FloatingBinarySearchable Domain, FloatingRandomAccessRange Codomain>
    VectorXr wrapped_linear_interpolate(const T& x_values, const Domain& x_array, const Codomain& val_array, const real_t wrap_period = 360.0)
    {
        const auto size_domain = std::ranges::size(x_array);
        using codomain_value_type = std::ranges::range_value_t<Codomain>;

        ArrayXr unwrapped(size_domain);
        auto ptr = std::ranges::data(val_array);
        for (Eigen::Index i = 0; i < static_cast<Eigen::Index>(size_domain); ++i) {
            unwrapped(i) = static_cast<real_t>(*ptr);
            ++ptr;
        }

        for (auto i = 1; i < size_domain; ++i) {
            const codomain_value_type diff = unwrapped(i - 1) - unwrapped(i);
            if (diff > 0.5_r * wrap_period) { unwrapped.tail(size_domain - i) += wrap_period; }
            else if (diff < -0.5_r * wrap_period) { unwrapped.tail(size_domain - i) -= wrap_period; }
        }
        const VectorXr raw_result = linear_interpolate(x_values, x_array, unwrapped);
        VectorXr result = raw_result.unaryExpr([wrap_period](real_t val) {
            val -= wrap_period * std::floor(val / wrap_period);
            return val;
        });
        return result;
    }
}

#endif // VENTUSGEN_INTERPOLATION_H
