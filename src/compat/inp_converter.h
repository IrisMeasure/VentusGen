// This function converts a TurbSim 2.0 input file (as string) into a .toml format,
// parsing the main file and processing associated user-provided files
// (time-series, spectra, or profile) if applicable.

#ifndef VENTUSGEN_COMPAT_INP_CONVERTER_H
#define VENTUSGEN_COMPAT_INP_CONVERTER_H

#include <algorithm>
#include <regex>
#include <string>
#include <string_view>
#include <vector>
#include <fmt/format.h>

#include "support_structs.h"
#include "compat_utils.h"
#include "main_inp.h"
#include "sub_inp.h"
#include "comments.h"

#include "../io/input/input_parameters.h"
#include "../core/constants.h"
#include "../result/result.h"
#include "../core/utils.h"

namespace ventusgen::compat {
    inline Result<ConvertedInp> convert_inp(const std::string &main_inp, const std::filesystem::path &abs_input_path) {
        ConvertedInp converted_inp{};
        std::string err_msg{};

        // TurbSim reads the .inp positionally and ignores everything past the last
        // field it consumes, so a trailing newline (which split_by_newline turns into
        // one extra empty element) or extra trailing lines are harmless.  Only a file
        // that is too short is a real error.
        std::vector<std::string> lines = utils::split_by_newline(main_inp);
        while (!lines.empty() && utils::trim_chars(lines.back(), " \t\n\r\f\v").empty()) {
            lines.pop_back();
        }
        if (lines.size() < 74) {
            return Result<ConvertedInp>::error(
                "The input file (.inp) does not conform to the standard 74-line TurbSim 2.0 format: "
                "at least 74 lines are required (trailing blank lines are ignored).");
        }

        converted_inp.toml = convert_main_inp_to_toml(lines);

        const auto turb_model_upper = utils::to_upper_copy(utils::trim_chars(extract_scalar(lines[30]).value, "\""));

        const auto is_usrinp = turb_model_upper == "USRINP";

        auto append_empty_toml = [](const std::string_view title, std::string &toml) {
            toml += fmt::format("[\"{}\"]{}", title, newline);
            toml += newline;
        };

        // Generic lambda for core processing logic
        // condition: Whether to parse this file type
        // title: TOML block title
        // file_path: Path to the external file
        // min_lines: Minimum lines required for a valid file
        // err_line_msg: Error message for insufficient line count
        // parser_fn: Parsing function (e.g., parse_timesr_inp, parse_user_spec_inp)
        // target_csv: Destination for the parsed CSV string
        auto process_user_file = [&append_empty_toml, &abs_input_path](
            const bool condition,
            const std::string_view title,
            const std::filesystem::path &file_path,
            const size_t min_lines,
            const std::string_view err_line_msg,
            auto parser_fn,
            std::string &err_message,
            std::string &toml,
            std::optional<std::string> &target_csv,
            std::optional<std::filesystem::path> &target_csv_path

            ) {
            // If condition is not met, append an empty block and return
            if (!condition) {
                append_empty_toml(title, toml);
                return;
            }
            // Try to read the file
            std::filesystem::path sub_input_path = file_path;
            if (!sub_input_path.is_absolute()) {
                sub_input_path = abs_input_path.parent_path() / sub_input_path;
            }

            target_csv_path = std::filesystem::path(sub_input_path).replace_extension(".csv");

            auto file_str_res = utils::read_text(sub_input_path);
            if (!file_str_res) {
                err_message += "\n" + file_str_res.message();
                append_empty_toml(title, toml);
                return;
            }
            // Read successful, split into lines
            const auto file_str = std::move(file_str_res).unwrap();
            auto user_lines = utils::split_by_newline(file_str);
            // Validate line count
            if (user_lines.size() < min_lines) {
                err_message += "\n" + std::string(err_line_msg);
                append_empty_toml(title, toml);
                return;
            }
            // Validation passed, execute parsing and append results
            auto [parsed_toml, parsed_csv] = parser_fn(user_lines);
            toml += parsed_toml;
            target_csv = parsed_csv;
        };
        // todo: The minimum line count restriction here needs to be re-checked

        process_user_file(
            is_usrinp,
            UserSpectra::title,
            utils::trim_chars(extract_scalar(lines[31]).value, "\""),
            14,
            "A legal user spectrum input file must have at least 14 lines.",
            convert_user_spec_inp,
            err_msg,
            converted_inp.toml,
            converted_inp.model_csv,
            converted_inp.model_csv_path
        );

        const auto profile_upper = utils::to_upper_copy(utils::trim_chars(extract_scalar(lines[36]).value, "\""));
        process_user_file(
            profile_upper == "USR",
            UserProfile::title,
            utils::trim_chars(extract_scalar(lines[37]).value, "\""),
            12,
            "A legal user profile input file must have at least 12 lines.",
            convert_user_profile_inp,
            err_msg,
            converted_inp.toml,
            converted_inp.profile_csv,
            converted_inp.profile_csv_path
        );

        write_ventus_options(converted_inp.toml);
        write_mann_parameters(converted_inp.toml);

        converted_inp.toml = format_toml_comments(converted_inp.toml);
        if (err_msg.empty()) { return Result<ConvertedInp>::success(std::move(converted_inp)); }

        if (err_msg[0] == '\n') { err_msg = err_msg.substr(1); }
        Status status = {
            Severity::warning,
            fmt::format("The main input file has been converted successfully."
                        " However, issues occurred when trying to convert user files:\n{}", err_msg)
        };
        return Result<ConvertedInp>::success(std::move(converted_inp), std::move(status));
    }
}

#endif // VENTUSGEN_COMPAT_INP_CONVERTER_H
