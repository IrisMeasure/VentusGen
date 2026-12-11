// A simple DataFrame to handle table data from sub-files.
//
// APIs ending with _s are safe and free of undefined behavior.
// The inf and sup functions are also safe.
//
// Many other APIs, however, may cause undefined behavior if used improperly,
// because exceptions are strictly disabled.
//
// This project only uses safe APIs.
//
// TODO: Handle unsafe APIs.

#ifndef VENTUSGEN_DATAFRAME_DATAFRAME_H
#define VENTUSGEN_DATAFRAME_DATAFRAME_H

#include <filesystem>
#include <initializer_list>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

#include "../core/aliases.h"
#include "../core/constants.h"
#include "../result/result.h"

namespace ventusgen {

    class DataFrame
    {
        std::vector<std::string> normed_titles{};
        std::vector<std::string> input_titles{};
        std::unordered_map<std::string, vec1d> data{};
        size_t rows = 0;
        size_t cols = 0;

        inline static const std::string empty_title {};
        inline static const vec1d empty_col = {};
        static Result<DataFrame> parse_csv_impl(const std::string& content,
                                 size_t max_row,
                                 double missing_value,
                                 char delimiter,
                                 const std::string& source_name);

    public:
        DataFrame() = default;
        explicit DataFrame(std::vector<std::string> columns);

        // Add row data
        [[deprecated("Unsafe and abandoned. Use read_csv_s() instead.")]]
        static DataFrame read_csv(const std::filesystem::path& file,
                                  size_t max_row = 0,
                                  double missing_value = fp64::qnan,
                                  char delimiter = ',');

        static Result<DataFrame> read_csv_s(const std::filesystem::path& file,
                          size_t max_row = 0,
                          double missing_value = fp64::qnan,
                          char delimiter = ',');
        static Result<DataFrame> read_csv_s(const std::string& content, size_t max_row= 0, double missing_value= fp64::qnan, char delimiter= ',');

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]")]]
        const vec1d& operator[](std::string_view column) const;

        // [[deprecated("An unsafe implementation, must ensure [row_idx] < n_row.")]]
        // vec1d operator[](size_t row_idx) const;

        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col.")]]
        [[nodiscard]] std::string get_title(size_t col_idx) const;
        [[nodiscard]] std::vector<std::string> get_titles() const;

        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col. Use col_s() instead.")]]
        [[nodiscard]] const vec1d& col(size_t col_idx) const;
        [[nodiscard]] const vec1d &col_s(size_t col_idx) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]")]]
        [[nodiscard]] DataFrame sort(const std::string& column, bool ascending = true) const;

        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col.")]]
        [[nodiscard]] DataFrame sort(size_t col_idx, bool ascending = true) const;

        [[nodiscard]] DataFrame sort_s(const std::string& column, bool ascending = true) const;
        [[nodiscard]] DataFrame sort_s(size_t col_idx, bool ascending = true) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles].")]]
        [[nodiscard]] DataFrame drop_duplicates(const std::string& column) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([subset]) is a subset of [normed_titles].")]]
        [[nodiscard]] DataFrame drop_duplicates(std::vector<std::string> subset = {}) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles].")]]
        [[nodiscard]] DataFrame drop(const std::string& column) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([subset]) is a subset of [normed_titles].")]]
        [[nodiscard]] DataFrame drop(const std::vector<std::string>& columns = {}) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]")]]
        [[nodiscard]] std::string get_input_title(const std::string& column) const;

        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col. use get_input_title_s() instead.")]]
        [[nodiscard]] std::string get_input_title(size_t col_idx) const;

        [[nodiscard]] std::string get_input_title_s(const std::string& column) const;
        [[nodiscard]] std::string get_input_title_s(size_t col_idx) const;

        [[nodiscard]] DataFrame resized(size_t size) const;
        [[nodiscard]] size_t size() const;
        [[nodiscard]] size_t col_count() const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]. "
                     "use sup() instead to get supremum (maximum).")]]
        [[nodiscard]] double max(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col. use sup() instead to get supremum (maximum).")]]
        [[nodiscard]] double max(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[nodiscard]] double overall_max(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]. "
             "use inf() instead to get infimum (minimum).")]]
        [[nodiscard]] double min(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col. use inf() instead to get infimum (minimum).")]]
        [[nodiscard]] double min(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[nodiscard]] double overall_min(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[nodiscard]] double sup(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] double sup(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] double overall_sup(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] double inf(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] double inf(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] double overall_inf(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[deprecated("An unsafe implementation, must ensure utils::normalize([column]) is in [normed_titles]. Maybe is_overall_valid() can help.")]]
        [[nodiscard]] bool is_valid(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[deprecated("An unsafe implementation, must ensure [col_idx] < n_col. Maybe is_overall_valid() can help")]]
        [[nodiscard]] bool is_valid(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[nodiscard]] bool is_overall_valid(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[nodiscard]] bool has_nan_s(std::string_view column, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] bool has_nan_s(size_t col_idx, size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;
        [[nodiscard]] bool has_overall_nan(size_t start_idx = 0, size_t end_idx = std::numeric_limits<size_t>::max()) const;

        [[deprecated("This is an empty implementation since exceptions are disabled.")]]
        static void check_col_idx(size_t col_idx);

        void print() const;
        void clear();

    private:
        static double sup_impl(const vec1d& col_data, size_t start_idx, size_t end_idx);
        static double inf_impl(const vec1d& col_data, size_t start_idx, size_t end_idx);
        static bool has_nan_impl(const vec1d& col_data, size_t start_idx, size_t end_idx);
        void sort_impl(const std::string& col_name, bool ascending = true);

        void append(std::initializer_list<double> row);
        void append(const vec1d& row);
    };
}


#endif // VENTUSGEN_DATAFRAME_DATAFRAME_H
