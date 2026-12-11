#include "dataframe.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <ranges>
#include <set>
#include <unordered_set>

#include <fmt/format.h>

#include "../result/result.h"
#include "../core/utils.h"

#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
    #pragma warning(disable: 4996)
#endif

// Constructor implementation
namespace ventusgen {
    using namespace fp64;
    namespace fs = std::filesystem;

    DataFrame::DataFrame(std::vector<std::string> columns) : input_titles(std::move(columns))
    {
        std::ranges::transform(input_titles, input_titles.begin(), [](const std::string& s) { return utils::trim_whitespace(s); });
        normed_titles.resize(input_titles.size());
        std::ranges::transform(input_titles, normed_titles.begin(), [](const std::string& s) { return utils::normalize(s); });
        std::unordered_set<std::string> seen_columns;
        for (const auto& c : normed_titles) { data[c]; }
        cols = normed_titles.size();
    }

    // Append row data implementation
    void DataFrame::append(const std::initializer_list<double> row)
    {
        size_t i = 0;
        for (const auto& val : row) { data[normed_titles[i++]].push_back(val); }
        rows++;
    }

    void DataFrame::append(const vec1d& row)
    {
        for (size_t i = 0; i < normed_titles.size(); ++i) { data[normed_titles[i]].push_back(row[i]); }
        rows++;
    }

    DataFrame DataFrame::read_csv(const fs::path& file, size_t max_row, double missing_value, char delimiter)
    {
        static constexpr size_t kib = 1024;
        static constexpr size_t mib = kib * kib;
        std::ifstream ifs(file, std::ios::binary);
        // 1. Sniff binary file
        {
            char peek[kib];
            ifs.read(peek, sizeof(peek));
            auto bytes_read = static_cast<size_t>(ifs.gcount());
            size_t non_printable = 0;
            for (size_t i = 0; i < bytes_read; ++i) {
                auto c = static_cast<unsigned char>(peek[i]);
                if (c < 32 && c != '\n' && c != '\r' && c != '\t') { non_printable++; }
            }
            ifs.clear();
            ifs.seekg(0);
        }
        // 2. Safe line-reading helper (uses std::getline instead of byte-by-byte reading to resolve the performance disaster)
        auto safe_getline = [&](std::string& out_line) -> bool {
            if (!std::getline(ifs, out_line)) {
                return false; // EOF or read failure
            }
            // Handle cross-platform \r\n or \r
            if (!out_line.empty() && out_line.back() == '\r') { out_line.pop_back(); }
            return true;
        };
        // 3. Parse the header and check for duplicate column names
        std::vector<std::string> kept_columns;
        std::string header_line;
        if (safe_getline(header_line)) {
            for (auto&& rng : header_line | std::views::split(delimiter)) {
                std::string col_s(rng.begin(), rng.end());
                kept_columns.push_back(std::move(col_s));
            }
        }

        DataFrame df(kept_columns);
        if (df.normed_titles.empty()) { return df; } // Guard against an empty header
        const size_t target_cols = df.normed_titles.size();
        if (max_row > 0) { for (const auto& col : df.normed_titles) { df.data[col].reserve(max_row); } }
        // 4. Read data row by row
        std::string line;
        size_t rows_read = 0;
        while (safe_getline(line)) {
            if (max_row > 0 && rows_read >= max_row) { break; }
            if (line.empty()) continue;
            size_t col_idx = 0;
            for (auto&& rng : line | std::views::split(delimiter)) {
                if (col_idx >= target_cols) break; // Ignore data beyond the number of header columns

                // Requirement 4: avoid unnecessary memory allocation by using string_view
                std::string_view cell_view(rng.begin(), rng.end());
                std::string cell = utils::normalize_fortran_exponent(utils::trim_whitespace(cell_view));

                const std::string& normed_col = df.normed_titles[col_idx];
                double val = 0.0;
                auto [ptr, ec] = std::from_chars(cell.data(), cell.data() + cell.size(), val);
                bool valid = (ec == std::errc()) && (ptr == cell.data() + cell.size());
                df.data[normed_col].push_back(valid ? val : missing_value);
                col_idx++;
            }
            // Requirement 2: write qnan when the column count is insufficient
            while (col_idx < target_cols) {
                const std::string& normed_col = df.normed_titles[col_idx];
                df.data[normed_col].push_back(qnan);
                col_idx++;
            }
            df.rows++;
            rows_read++;
        }
        // Requirement 5: unconditionally reclaim memory
        // todo: consider removing
        for (const auto& col : df.normed_titles) { df.data[col].shrink_to_fit(); }
        return df;
    }

    Result<DataFrame> DataFrame::parse_csv_impl(const std::string& content,
                                                size_t max_row,
                                                double missing_value,
                                                char delimiter,
                                                const std::string& source_name)
    {
        static constexpr size_t mib = 1024 * 1024;
        std::istringstream iss(content);

        auto getline_s = [&source_name](std::istream& in) -> Result<std::string> {
            std::string out_line;
            if (!std::getline(in, out_line)) { return Result<std::string>::error("EOF or read failure"); }
            if (!out_line.empty() && out_line.back() == '\r') { out_line.pop_back(); }
            if (out_line.size() > mib) { return Result<std::string>::error("Line too long, possibly binary: " + source_name); }
            return Result<std::string>::success(std::move(out_line));
        };

        // Parse the header
        std::vector<std::string> kept_columns;
        const auto header_line_result = getline_s(iss);
        if (!header_line_result) { return Result<DataFrame>::error(header_line_result.message()); }

        const std::string& header_line = *header_line_result;

        for (auto&& rng : header_line | std::views::split(delimiter)) {
            std::string col_s(rng.begin(), rng.end());
            kept_columns.push_back(std::move(col_s));
        }

        std::unordered_set<std::string> seen_columns;
        for (const auto& raw_col : kept_columns) {
            // Mimic the constructor logic: trim and normalize
            std::string trimmed = utils::trim_whitespace(raw_col);
            std::string normed = utils::normalize(trimmed);
            if (normed.empty()) {
                return Result<DataFrame>::error(
                    fmt::format("Column name is empty or invalid in: {}", source_name)
                );
            }
            // insert returning false means the element already exists (duplicate)
            if (!seen_columns.insert(normed).second) {
                return Result<DataFrame>::error(
                    fmt::format("Duplicate column name \"{}\"' found in: {}", normed, source_name)
                );
            }
        }

        DataFrame df(kept_columns);
        if (df.normed_titles.empty()) { return Result<DataFrame>::success(std::move(df), {Severity::warning, "No column in: " + source_name}); }

        const size_t target_cols = df.normed_titles.size();
        if (max_row > 0) { for (const auto& col : df.normed_titles) { df.data[col].reserve(max_row); } }

        std::string line;
        size_t rows_read = 0;
        while (true) {
            auto line_result = getline_s(iss);
            if (!line_result) {
                if (iss.eof()) { break; }
                return Result<DataFrame>::error(line_result.message());
            }

            line = *std::move(line_result);
            if (max_row > 0 && rows_read >= max_row) { break; }
            if (line.empty()) continue;

            size_t col_idx = 0;
            for (auto&& rng : line | std::views::split(delimiter)) {
                if (col_idx >= target_cols) break;

                std::string_view cell_view(rng.begin(), rng.end());
                std::string cell = utils::normalize_fortran_exponent(utils::trim_whitespace(cell_view));

                const std::string& normed_col = df.normed_titles[col_idx];
                double val = 0.0;
                auto [ptr, ec] = std::from_chars(cell.data(), cell.data() + cell.size(), val);
                bool valid = (ec == std::errc()) && (ptr == cell.data() + cell.size());
                df.data[normed_col].push_back(valid ? val : missing_value);
                col_idx++;
            }

            while (col_idx < target_cols) {
                const std::string& normed_col = df.normed_titles[col_idx];
                df.data[normed_col].push_back(qnan);
                col_idx++;
            }
            df.rows++;
            rows_read++;
        }
        return Result<DataFrame>::success(std::move(df));
    }

    Result<DataFrame> DataFrame::read_csv_s(const fs::path& file, size_t max_row, double missing_value, char delimiter)
    {
        // 1. Use utils::read_text to uniformly handle file opening, reading, size-limit checking, and binary sniffing
        auto text_result = utils::read_text(file);
        if (!text_result) { return Result<DataFrame>::error(text_result.message()); }

        const std::string& content = *text_result;

        // 2. Check for an empty file
        if (content.empty()) { return Result<DataFrame>::error("Empty file: " + file.string()); }

        // 3. Delegate to the core parsing logic
        return parse_csv_impl(content, max_row, missing_value, delimiter, file.string());
    }

    // --- Overload 2: accepts string content ---
    Result<DataFrame> DataFrame::read_csv_s(const std::string& content, size_t max_row, double missing_value, char delimiter)
    {
        // 1. Check for empty content
        if (content.empty()) { return Result<DataFrame>::error("Empty content"); }

        // 2. Use utils::check_binary to directly sniff in-memory data for binary content
        if (auto bin_status = utils::check_binary(content); !bin_status) {
            return Result<DataFrame>::error(bin_status.message());
        }

        // 3. Delegate to the core parsing logic
        return parse_csv_impl(content, max_row, missing_value, delimiter, "content");
    }

    // operator[] implementation: const version
    const vec1d& DataFrame::operator[](std::string_view column) const { return data.at(utils::normalize(column)); }

    const vec1d& DataFrame::col(const size_t col_idx) const
    {
        check_col_idx(col_idx);
        return data.at(normed_titles[col_idx]);
    }

    const vec1d& DataFrame::col_s(const size_t col_idx) const
    {
        if (col_idx >= normed_titles.size())
            return empty_col;
        return data.at(normed_titles[col_idx]);
    }

    std::string DataFrame::get_title(const size_t col_idx) const
    {
        check_col_idx(col_idx);
        return normed_titles[col_idx];
    }

    // Private implementation: directly modifies the current object's data
    void DataFrame::sort_impl(const std::string& col_name, bool ascending)
    {
        // 1. Get a reference to the target column
        const auto& sort_col = this->data.at(col_name);

        // 2. Generate the index array [0, 1, ..., rows-1]
        std::vector<size_t> indices(this->rows);
        std::iota(indices.begin(), indices.end(), 0);

        // 3. Sort the indices using C++20 Ranges
        auto cmp = [&](size_t a, size_t b) { return ascending ? sort_col[a] < sort_col[b] : sort_col[a] > sort_col[b]; };
        std::ranges::sort(indices, cmp);

        // 4. Reorder all columns according to the sorted indices
        for (const auto& c : this->normed_titles) {
            vec1d new_col(this->rows);
            for (size_t i = 0; i < this->rows; ++i) { new_col[i] = this->data[c][indices[i]]; }
            this->data[c] = std::move(new_col);
        }
    }

    DataFrame DataFrame::sort(const std::string& column, const bool ascending) const
    {
        DataFrame result = *this;
        result.sort_impl(utils::normalize(column), ascending);
        return result;
    }

    DataFrame DataFrame::sort(size_t col_idx, const bool ascending) const
    {
        DataFrame result = *this;
        const std::string& col_name = result.normed_titles[col_idx];
        result.sort_impl(col_name, ascending);
        return result;
    }

    [[nodiscard]] DataFrame DataFrame::sort_s(const std::string& column, bool ascending) const
    {
        const auto normed_column = utils::normalize(column);
        if (std::ranges::find(normed_titles, normed_column) == std::ranges::end(normed_titles)) {
            return *this;
        }
        DataFrame result = *this;
        result.sort_impl(normed_column, ascending);
        return result;
    }

    [[nodiscard]] DataFrame DataFrame::sort_s(size_t col_idx, bool ascending) const
    {
        if (col_idx >= normed_titles.size()){
            return *this;
        }
        DataFrame result = *this;
        result.sort_impl(normed_titles[col_idx], ascending);
        return result;
    }


    // Drop duplicates implementation: returns a new object
    DataFrame DataFrame::drop_duplicates(std::vector<std::string> subset) const
    {
        // 1. Copy the current object (deep copy)
        DataFrame result = *this;
        std::vector<std::string> normed_subset;
        normed_subset.resize(subset.size());
        std::ranges::transform(subset, normed_subset.begin(), [](const std::string& s) { return utils::normalize(s); });

        if (normed_subset.empty()) { normed_subset = result.normed_titles; }

        std::set<vec1d> seen; // Set used to detect duplicates
        std::vector<size_t> keep_indices;

        for (size_t i = 0; i < result.rows; ++i) {
            vec1d row_key;
            row_key.reserve(normed_subset.size());
            for (const auto& c : normed_subset) { row_key.push_back(result.data[c][i]); }
            // Keep the row if its features have not appeared before
            if (seen.insert(row_key).second) { keep_indices.push_back(i); }
        }

        // 2. If deduplication occurred, update the copied object's data
        if (keep_indices.size() < result.rows) {
            for (const auto& c : result.normed_titles) {
                vec1d new_col;
                new_col.reserve(keep_indices.size());
                for (size_t i : keep_indices) { new_col.push_back(result.data[c][i]); }
                result.data[c] = std::move(new_col);
            }
            result.rows = keep_indices.size();
        }

        // 3. Return the new object
        return result;
    }

    DataFrame DataFrame::drop_duplicates(const std::string& column) const { return drop_duplicates(std::vector{column}); }

    DataFrame DataFrame::drop(const std::string& column) const { return drop(std::vector{column}); }

    DataFrame DataFrame::drop(const std::vector<std::string>& columns) const
    {
        // 1. Normalize the input column names
        std::vector<std::string> normed_columns;
        normed_columns.reserve(columns.size());
        std::ranges::transform(columns, std::back_inserter(normed_columns), [](const std::string& s) { return utils::normalize(s); });

        std::unordered_set drop_set(normed_columns.begin(), normed_columns.end());
        DataFrame df;
        df.rows = this->rows;

        assert(this->normed_titles.size() == this->input_titles.size());

        for (size_t i = 0; i < this->normed_titles.size(); ++i) {
            const auto& normed = this->normed_titles[i];
            if (drop_set.contains(normed)) { continue; }
            const auto& input = this->input_titles[i];
            df.normed_titles.push_back(normed);
            df.input_titles.push_back(input);
            df.data[normed] = this->data.at(normed); // Copy the data as well
        }

        return df;
    }

    DataFrame DataFrame::resized(const size_t size) const
    {
        if (size == rows) { return *this; }
        DataFrame df{this->input_titles};

        for (const auto& col : df.normed_titles) {
            df.data[col].resize(size);
            const size_t copy_count = std::min(size, this->rows);
            std::copy_n(this->data.at(col).cbegin(), copy_count, df.data[col].begin());
        }
        df.rows = size;
        return df;
    }

    std::string DataFrame::get_input_title(const std::string& column) const
    {
        const auto normed_column = utils::normalize(column);
        if (const auto it = std::ranges::find(normed_titles, normed_column); it != normed_titles.end()) {
            return input_titles[it - normed_titles.begin()];
        }
        return {};
    }

    std::string DataFrame::get_input_title(const size_t col_idx) const
    {
        check_col_idx(col_idx);
        return input_titles[col_idx];
    }

    std::string DataFrame::get_input_title_s(const std::string& column) const
    {
        const auto normed_column = utils::normalize(column);
        if (const auto it = std::ranges::find(normed_titles, normed_column); it != normed_titles.end()) {
            return input_titles[it - normed_titles.begin()];
        }
        return empty_title;
    }

    std::string DataFrame::get_input_title_s(const size_t col_idx) const
    {
        if (col_idx >= cols) { return empty_title; }
        return input_titles[col_idx];
    }

    size_t DataFrame::size() const { return rows; }
    size_t DataFrame::col_count() const { return cols; }
    std::vector<std::string> DataFrame::get_titles() const { return input_titles; }

    void DataFrame::check_col_idx(size_t col_idx)
    {
        // Keep as a placeholder.
    }

    // Print implementation
    void DataFrame::print() const
    {
        for (const auto& c : input_titles) fmt::print("{:>8} ", c);
        fmt::print("\n");

        for (size_t i = 0; i < rows; ++i) {
            for (const auto& c : normed_titles) { fmt::print("{:>8.2f} ", data.at(c)[i]); }
            fmt::print("\n");
        }
        fmt::print("\n");
    }

    void DataFrame::clear() { *this = DataFrame(); }
}
