//
// Validates user-provided data tables for turbulence simulation inputs.
// Provides validation for user-defined spectra (USRINP) and user-defined wind profiles.

#include "user_data.h"
#include <fmt/format.h>
#include "base.h"
#include "../core/constants.h"
#include "../dataframe/dataframe.h"
#include "../io/input/input_parameters.h"
#include "validate_ventus.h"

namespace ventusgen::validation {
    using namespace fp64;

    static void validate_nan(const DataFrame& df, const size_t desired_rows,
                             const size_t desired_cols, std::string_view file_name, StatusAggregator& collector)
    {
        for (size_t i = 0; i < desired_cols; ++i) {
            constexpr auto basic_nan_msg = "Column [{}] (Index {}) in the provided {} table contains NaN values.";
            const auto no_nan_rule = [=](const DataFrame &d) {return !d.has_nan_s(i, 0, desired_rows);};
            collector += validate_if(df.col_count() >= desired_cols && static_cast<bool>(desired_rows), df, no_nan_rule,
                fmt::format(basic_nan_msg, df.get_input_title_s(i), i + 1, file_name));
        }
    }

    static void validate_usrinp(const InputParameters& inputs, const DataFrame& df, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &user_spec = inputs.user_defined_spectra;
        constexpr int desired_cols = 4;

        // Validate user file
        // num_usr_f must be greater than or equal to 3
        const auto num_msg = R"(must be an integer greater than or equal to 3.)";
        collector += validate(user_spec.num_usr_f, is_int && VAR >= 3, num_msg);
        collector += validate(user_spec.spec_scale1, VAR > 0 , pos_msg);
        collector += validate(user_spec.spec_scale2, VAR > 0 , pos_msg);
        collector += validate(user_spec.spec_scale3, VAR > 0 , pos_msg);

        // Validate table validity
        // Validate row count
        const auto rows = static_cast<int64>(df.size());
        constexpr auto basic_rows_msg = "The provided PSD table has {} rows, which is {} than [NumUSRf].{}";
        const auto less_rows_msg = fmt::format(basic_rows_msg, rows, "less", "");
        collector += validate(user_spec.num_usr_f, VAR <= rows, less_rows_msg);
        const auto more_rows_msg = fmt::format(basic_rows_msg, rows, "greater", " Extra data will be ignored.");
        collector += warn(user_spec.num_usr_f, VAR < rows && is_int, more_rows_msg);

        // Validate column count
        const auto cols = static_cast<int64>(df.col_count());
        constexpr auto col_meanings = "\ncolumn 1: frequency (Hz)"
        "\ncolumns 2-4: PSD values (m^2/s) of wind velocity in the u, v, and w directions";

        constexpr auto basic_enough_col_msg = "The provided PSD table has {} columns. It must contain at least {} columns, which represent:{}";
        const auto enough_cols_msg = fmt::format(basic_enough_col_msg, cols, desired_cols, col_meanings);
        collector += validate(cols, VAR >= desired_cols, enough_cols_msg);
        constexpr auto basic_more_col_msg = "The provided PSD table has {} columns. Only the first {} columns are used, which represent:{}"
        "\nAny additional columns will be ignored.";
        const auto more_cols_msg = fmt::format(basic_more_col_msg, cols, desired_cols, col_meanings);
        collector += warn(cols, VAR > desired_cols, more_cols_msg);

        // TurbSim allow negative frequencies, VG also allows here.
        // No validation is needed when the read column count does not meet the requirement
        const auto is_valid_num = when(user_spec.num_usr_f,  is_int && VAR >= 3);
        const auto num_usr_f = is_valid_num ? *std::get_if<int64>(&user_spec.num_usr_f.second) : 0;
        validate_nan(df, num_usr_f, desired_cols, "PSD", collector);
        for (int i = 0; i < desired_cols; ++i) {
            // PSD columns are required to be greater than 0
            constexpr auto basic_pos_msg = "Column {} in the provided PSD table contains non-positive values.";
            collector += validate_if(i > 0 && cols >= desired_cols && is_valid_num, df.inf(i, 0, num_usr_f), VAR > 0, fmt::format(basic_pos_msg, i + 1));
        }

        // Frequencies must not be duplicated
        constexpr size_t freq_idx = 0;
        const auto dupe_freq_msg = fmt::format("[{}] column in provided PSD table contains duplicates.", df.get_input_title_s(freq_idx));
        collector += validate(df.col_s(freq_idx), pred::no_dupe<vec1d>(), dupe_freq_msg);
    }

    static void validate_general_user_profile(const InputParameters& inputs, const DataFrame& df, StatusAggregator& collector) {
        const auto &user_profile = inputs.user_defined_profile;
        constexpr int desired_cols = 3;

        const auto cols = static_cast<int64>(df.col_count());
        constexpr auto col_meanings = "\ncolumn 1: height (m)"
        "\ncolumn 2: wind speed (m/s)"
        "\ncolumn 3: wind direction (deg, counter-clockwise)";
        constexpr auto basic_enough_col_msg = "The provided profile table has {} columns. It must contain at least {} columns, which represent:{}";
        constexpr auto basic_more_col_msg = "The provided profile table has {} columns. Only the first {} columns are used, which represent:{}"
                                    "\nAny additional columns will be ignored.";

        const auto enough_cols_msg = fmt::format(basic_enough_col_msg, cols, desired_cols, col_meanings);
        collector += validate(cols, VAR >= desired_cols, enough_cols_msg);
        const auto more_cols_msg = fmt::format(basic_more_col_msg, cols, desired_cols, col_meanings);
        collector += warn(cols, VAR > desired_cols, more_cols_msg);

        const auto is_valid_num = when(user_profile.num_usr_z,  (is_int && VAR >= 1));
        const auto num_usr_z = is_valid_num ? std::get<int64>(user_profile.num_usr_z.second) : 0;
        validate_nan(df, num_usr_z, desired_cols, "profile", collector);
    }

    static void validate_user_profile(const InputParameters& inputs, const DataFrame& df, StatusAggregator& collector)
    {
        const auto &user_profile = inputs.user_defined_profile;

        // Validate user file
        const auto num_msg = R"(must be a positive integer)";
        collector += validate(user_profile.num_usr_z, (is_int && VAR >= 1), num_msg);
        collector += validate(user_profile.std_scale1, VAR > 0 , pos_msg);
        collector += validate(user_profile.std_scale2, VAR > 0 , pos_msg);
        collector += validate(user_profile.std_scale3, VAR > 0 , pos_msg);

        // The height column must not contain duplicates
        constexpr size_t height_idx = 0;
        const auto dupe_freq_msg = fmt::format("[{}] column (the first column, height) in provided profile table contains duplicates.", df.get_input_title_s(height_idx));
        collector += validate(df.col_s(height_idx), pred::no_dupe<vec1d>(), dupe_freq_msg);

        // Validate table validity
        // Row count
        const auto rows = static_cast<int64>(df.size());
        constexpr auto basic_rows_msg = "The provided profile table has {} rows, which is {} than [NumUSRZ]{}.";
        const auto less_rows_msg = fmt::format(basic_rows_msg, rows, "less", "");
        collector += validate(user_profile.num_usr_z, VAR <= rows, less_rows_msg);
        const auto more_rows_msg = fmt::format(basic_rows_msg, rows, "greater", " Extra data will be ignored.");
        collector += warn(user_profile.num_usr_z, VAR < rows && is_int, more_rows_msg);

        validate_general_user_profile(inputs, df, collector);

    }

    StatusAggregator validate_user_data(const InputParameters &inputs, const UserData &user_data)
    {
        StatusAggregator vc{};
        const auto &met = inputs.meteorological_boundary_conditions;
        const bool is_usrinp = when(met.turb_model, "USRINP");
        const bool is_user_profile = when(met.wind_profile_type, "USR");
        const bool is_uexpr = when(met.turb_model, "UEXPR");
        const bool is_hdexpr = when(met.turb_model, "HDEXPR");

        if (is_usrinp) { validate_usrinp(inputs, user_data.model_df, vc); }
#ifdef USE_EXPR
        else if (is_uexpr) { ventus::validation::validate_expr(true, user_data.expr, vc); }
        else if (is_hdexpr) { ventus::validation::validate_expr(false, user_data.expr, vc); }
#endif
        if (is_user_profile) { validate_user_profile(inputs, user_data.profile_df, vc); }

        return vc;
    }

}
