//
// Implements statistical helpers for the DataFrame class, including column-wise and overall max, min, sup, inf, validity, and NaN detection.

#include <algorithm>
#include <filesystem>
#include <ranges>

#include <fmt/format.h>

#include "dataframe.h"
#include "../core/aliases.h"
#include "../core/constants.h"
#include "../core/utils.h"

#if defined(__clang__) || defined(__GNUC__)
    // This catches pure Clang, pure GCC, and clang-cl!
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
    // This catches only pure MSVC
    #pragma warning(disable: 4996)
#endif

namespace ventusgen {
    using namespace fp64;

    double DataFrame::max(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);
        // if (it == data.end()) { throw std::out_of_range("Column not found: " + std::string(column)); }
        const auto& col_data = it->second;

        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return qnan; }

        auto is_finite = [](double x) { return std::isfinite(x); };
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx) | std::views::filter(is_finite);

        if (valid_view.empty()) { return qnan; }
        return std::ranges::max(valid_view);
    }

    double DataFrame::max(const size_t col_idx, size_t start_idx, size_t end_idx) const
    {
        check_col_idx(col_idx);
        const auto& col_data = data.at(normed_titles[col_idx]);
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return qnan; }
        auto is_finite = [](double x) { return std::isfinite(x); };
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx) | std::views::filter(is_finite);
        if (valid_view.empty()) { return qnan; }
        return std::ranges::max(valid_view);
    }

    double DataFrame::overall_max(size_t start_idx, size_t end_idx) const
    {
        if (rows == 0 || cols == 0) return qnan;
        double temp_max = neg_inf;
        bool found = false;
        for (size_t i = 0; i != cols; ++i) {
            const double col_i_max = max(i, start_idx, end_idx);
            if (std::isnan(col_i_max)) { continue; }
            if (temp_max < col_i_max) {
                temp_max = col_i_max;
                found = true;
            }
        }
        return found ? temp_max : qnan;
    }

    double DataFrame::min(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);
        // if (it == data.end()) { throw std::out_of_range("Column not found: " + std::string(column)); }
        const auto& col_data = it->second;

        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return qnan; }

        auto is_finite = [](double x) { return std::isfinite(x); };
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx) | std::views::filter(is_finite);

        if (valid_view.empty()) { return qnan; }
        return std::ranges::min(valid_view);
    }

    double DataFrame::min(const size_t col_idx, size_t start_idx, size_t end_idx) const
    {
        check_col_idx(col_idx);
        const auto& col_data = data.at(normed_titles[col_idx]);
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return qnan; }
        auto is_finite = [](double x) { return std::isfinite(x); };
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx) | std::views::filter(is_finite);
        if (valid_view.empty()) { return qnan; }
        return std::ranges::min(valid_view);
    }

    double DataFrame::overall_min(size_t start_idx, size_t end_idx) const
    {
        if (rows == 0 || cols == 0) return qnan;
        double temp_min = pos_inf;
        bool found = false;
        for (size_t i = 0; i != cols; ++i) {
            const double col_i_min = min(i, start_idx, end_idx);
            if (std::isnan(col_i_min)) { continue; }
            if (temp_min > col_i_min) {
                temp_min = col_i_min;
                found = true;
            }
        }
        return found ? temp_min : qnan;
    }

    double DataFrame::sup_impl(const vec1d& col_data, size_t start_idx, size_t end_idx)
    {
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return neg_inf; }
        double max_val = neg_inf;
        for (size_t i = start_idx; i < end_idx; ++i) {
            double val = col_data[i];

            // Filter out NaN
            if (std::isnan(val)) continue;
            if (val > max_val) {
                max_val = val;
                // Short-circuit optimization: if positive infinity is encountered, no larger value is possible, return directly
                if (max_val == pos_inf) { return pos_inf; }
            }
        }
        return max_val;
    }

    double DataFrame::sup(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);

        if (it == data.end()) { return neg_inf; }

        // After finding the data, delegate directly to impl
        return sup_impl(it->second, start_idx, end_idx);
    }

    double DataFrame::sup(const size_t col_idx, size_t start_idx, size_t end_idx) const
    {

        if (col_idx >= cols) { return neg_inf; }

        // After finding the data, delegate directly to impl
        return sup_impl(data.at(normed_titles[col_idx]), start_idx, end_idx);
    }

    double DataFrame::overall_sup(size_t start_idx, size_t end_idx) const
    {
        if (rows == 0 || cols == 0) return neg_inf;
        double temp_sup = neg_inf;
        for (size_t i = 0; i != cols; ++i) {
            const double coi_i_sup = sup(i, start_idx, end_idx);
            if (coi_i_sup == pos_inf) { return pos_inf; }
            if (temp_sup < coi_i_sup) { temp_sup = coi_i_sup; }
        }
        return temp_sup;
    }

    double DataFrame::inf_impl(const vec1d& col_data, size_t start_idx, size_t end_idx)
    {
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return pos_inf; }
        double min_val = pos_inf;
        for (size_t i = start_idx; i < end_idx; ++i) {
            double val = col_data[i];
            if (std::isnan(val)) continue;
            if (val < min_val) {
                min_val = val;
                if (min_val == neg_inf) { return neg_inf; }
            }
        }
        return min_val;
    }

    double DataFrame::inf(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);
        if (it == data.end()) { return pos_inf; }
        return inf_impl(it->second, start_idx, end_idx); // delegate
    }

    // Lookup by index: responsible for bounds checking and at, then delegate to _impl
    double DataFrame::inf(const size_t col_idx, size_t start_idx, size_t end_idx) const
    {
        if (col_idx >= cols) { return pos_inf; }
        return inf_impl(data.at(normed_titles[col_idx]), start_idx, end_idx); // delegate
    }

    double DataFrame::overall_inf(size_t start_idx, size_t end_idx) const
    {

        if (rows == 0 || cols == 0) return pos_inf;

        double temp_inf = pos_inf; // Initialize to positive infinity
        for (size_t i = 0; i != cols; ++i) {
            const double col_i_inf = inf(i, start_idx, end_idx); // Call the inf version
            if (col_i_inf == neg_inf) {
                // Short-circuit optimization: if any column's infimum is negative infinity, the overall must be negative infinity
                return neg_inf;
            }

            if (temp_inf > col_i_inf) {
                // Find the smallest infimum among all columns
                temp_inf = col_i_inf;
            }
        }
        return temp_inf;
    }

    bool DataFrame::is_valid(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);
        // if (it == data.end()) { throw std::out_of_range("Column not found: " + std::string(column)); }
        const auto& col_data = it->second;
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return true; }
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx);
        return std::ranges::all_of(valid_view, [](double x) { return std::isfinite(x); });
    }

    bool DataFrame::is_valid(size_t col_idx, size_t start_idx, size_t end_idx) const
    {
        check_col_idx(col_idx);
        const auto& col_data = data.at(normed_titles[col_idx]);
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return true; }
        auto valid_view = col_data | std::views::drop(start_idx) | std::views::take(end_idx - start_idx);
        return std::ranges::all_of(valid_view, [](double x) { return std::isfinite(x); });
    }

    bool DataFrame::is_overall_valid(size_t start_idx, size_t end_idx) const
    {
        for (size_t i = 0; i < cols; ++i) { if (!is_valid(i, start_idx, end_idx)) { return false; } }
        return true;
    }

    bool DataFrame::has_nan_impl(const vec1d& col_data, size_t start_idx, size_t end_idx)
    {
        end_idx = std::min(end_idx, col_data.size());
        if (start_idx >= end_idx) { return false; }
        for (size_t i = start_idx; i < end_idx; ++i) { if (std::isnan(col_data[i])) { return true; } }
        return false;
    }

    bool DataFrame::has_nan_s(std::string_view column, size_t start_idx, size_t end_idx) const
    {
        const std::string normed_column = utils::normalize(column);
        const auto it = data.find(normed_column);
        if (it == data.end()) { return false; }
        return has_nan_impl(it->second, start_idx, end_idx);
    }

    bool DataFrame::has_nan_s(size_t col_idx, size_t start_idx, size_t end_idx) const
    {
        if (col_idx >= cols) { return false; }
        const auto& col_data = data.at(normed_titles[col_idx]);
        return has_nan_impl(col_data, start_idx, end_idx);
    }

    bool DataFrame::has_overall_nan(size_t start_idx, size_t end_idx) const
    {
        for (size_t i = 0; i < cols; ++i) { if (has_nan_s(i, start_idx, end_idx)) { return true; } }
        return false;
    }
}
