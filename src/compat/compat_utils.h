// Utility functions for handling TurbSim compatibility.

#ifndef VENTUSGEN_COMPAT_COMPAT_UTILS_H
#define VENTUSGEN_COMPAT_COMPAT_UTILS_H

#include <algorithm>
#include <cassert>
#include <charconv>
#include <string>
#include <string_view>
#include <type_traits>
#include <fmt/format.h>

#include "../core/aliases.h"
#include "../core/constants.h"
#include "../core/utils.h"

namespace ventusgen::compat {
    inline std::string regularize_scalar_value(const std::string &value) {
        // Trim leading/trailing whitespace
        std::string stripped_value = utils::trim_chars(value, " \t\n\r\"'");

        if (stripped_value.empty()) {
            return "\"\""; // Handle empty string
        }
        // (1) Check if it is a number using std::from_chars
        double num_val = 0.0;
        // std::from_chars doesn't skip leading spaces, so stripped_value is safe
        auto [ptr, ec] = std::from_chars(stripped_value.data(),
                                         stripped_value.data() + stripped_value.size(),
                                         num_val);

        // If parsing succeeds and pointer reaches end (entire string is a number)
        if (ec == std::errc() && ptr == stripped_value.data() + stripped_value.size()) {
            return stripped_value; // Return as is
        }

        // (2) Check if it is a boolean (T/F)
        const auto value_lower = utils::to_lower_copy(stripped_value);
        if (value_lower == "true" || value_lower == "t") { return "true"; }
        if (value_lower == "false" || value_lower == "f") { return "false"; }

        // (3) Normalize paths
        std::ranges::replace(stripped_value, '\\', '/');

        return "\"" + stripped_value + "\"";
    }

    inline ValueComment extract_scalar(const std::string &line) {
        // Trim whitespace from line
        std::string trimmed_line = utils::trim_chars(line, " \t\n\r\f\v");
        if (trimmed_line.empty()) { return {}; }

        // Split line into value and remaining part (comment)
        const size_t end = trimmed_line.find_first_of(" \t");
        std::string value;
        std::string rest;
        if (end == std::string::npos) {
            value = trimmed_line;
        } else {
            value = trimmed_line.substr(0, end);
            rest = utils::trim_chars(trimmed_line.substr(end), " \t\n\r\f\v");
        }
        // TurbSim may list several file names separated by commas; only the first
        // one is read, so drop the trailing separator before regularizing it.
        while (!value.empty() && value.back() == ',') { value.pop_back(); }
        return {.value = std::move(regularize_scalar_value(value)), .comment = std::move(rest)};
    }

    inline void add_2d_array_to_toml(const TomlPair &pair, const std::string &line, std::string &toml,
                                     const std::string_view replacement_comment = {}) {
        auto [value, comment] = extract_scalar(line);
        const std::string original_comment = comment;
        const std::string_view shown_comment =
                replacement_comment.empty() ? std::string_view{original_comment} : replacement_comment;
        const auto keep_original = [&] {
            if (!replacement_comment.empty() && !original_comment.empty()) {
                toml += fmt::format("# TurbSim original: {}{}", original_comment, newline);
            }
        };

        const auto trimmed_value = utils::trim_chars(value, " \t\n\r\"'");

        // Handle special DEFAULT case
        if (utils::to_upper_copy(trimmed_value) == "DEFAULT") {
            toml += fmt::format("{} = \"{}\" # {}{}", pair.first, trimmed_value, shown_comment, newline);
            keep_original();
            return;
        }

        // Check if the input is a single number
        const auto stripped_line = utils::trim_chars(line, " \t\n\r\"'");
        double number;
        auto [ptr1, ec1] = std::from_chars(stripped_line.data(),
                                           stripped_line.data() + stripped_line.size(),
                                           number);

        const std::string number1_str = ptr1 != stripped_line.data()
                                            ? std::string(stripped_line.data(), ptr1)
                                            : stripped_line;

        // If it's a single number, treat as a scalar
        if (number1_str == stripped_line) {
            toml += fmt::format("{} = {} # {}{}", pair.first, value, shown_comment, newline);
            keep_original();
            return;
        }

        // Handle numeric ranges/arrays (e.g., "1, 2")
        const auto stripped_line2 = utils::trim_chars(std::string(ptr1, stripped_line.data() + stripped_line.size()),
                                                      " \t\n\r\"'");
        auto [ptr2, ec2] = std::from_chars(stripped_line2.data(),
                                           stripped_line2.data() + stripped_line2.size(),
                                           number);
        const std::string number2_str =
                ptr2 != stripped_line2.data() ? std::string(stripped_line2.data(), ptr2) : "nan";

        // Clean up comment quotes if present
        comment = utils::trim_chars(std::string(ptr2, stripped_line2.data() + stripped_line2.size()));
        if (!comment.empty() && (comment[0] == '"' || comment[0] == '\'')) {
            comment = utils::trim_chars(comment.substr(1, comment.size()));
        }

        toml += fmt::format("{} = [{}, {}] # {}{}", pair.first, number1_str, number2_str, shown_comment, newline);
        keep_original();
    }

    // TOML literal of a variant value, used when a struct default is written into a
    // deck. A double keeps a decimal point or an exponent so that it reads back as a
    // double rather than as an integer: both pass is_real (it accepts int and double),
    // but the key is documented as a real, and its type should not depend on whether the
    // value happens to be whole.
    inline std::string toml_literal(const TomlVariant &value)
    {
        return std::visit([](const auto &v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, bool>) {
                return v ? "true" : "false";
            }
            else if constexpr (std::is_same_v<T, int64>) {
                return fmt::format("{}", v);
            }
            else if constexpr (std::is_same_v<T, double>) {
                auto text = fmt::format("{}", v);
                if (text.find_first_of(".eE") == std::string::npos) { text += ".0"; }
                return text;
            }
            else if constexpr (std::is_same_v<T, std::string>) {
                return fmt::format("\"{}\"", v);
            }
            else if constexpr (std::is_same_v<T, vec1d>) {
                std::string out{"["};
                for (vec1d::size_type i = 0; i < v.size(); ++i) {
                    if (i != 0) { out += ", "; }
                    out += fmt::format("{}", v[i]);
                }
                return out + "]";
            }
            else {
                // monostate. Only keys that carry a default may be written through this
                // path: an empty literal would emit unparseable TOML (`Key =  # comment`),
                // which is loud but should be caught here instead.
                assert(false && "toml_literal: key without a default");
                return {};
            }
        }, value);
    }

    // Writes `key = <value carried by the pair> # comment`. Used for keys whose value
    // is a struct default (input_parameters.h) instead of a value inherited from the
    // .inp file, so the default is written down exactly once.
    inline void add_defaulted_to_toml(const TomlPair &pair, const std::string_view comment, std::string &toml)
    {
        toml += fmt::format("{} = {} # {}{}", pair.first, toml_literal(pair.second), comment, newline);
    }

    inline void add_scalar_to_toml(const TomlPair &pair, const std::string &line, std::string &toml) {
        auto [value, comment] = extract_scalar(line);
        // Fortran numeric values may use D exponents; TOML/C++ expect E.
        if (!value.empty() && value.front() != '"' && value.front() != '\'') {
            value = utils::normalize_fortran_exponent(std::move(value));
        }
        toml += fmt::format("{} = {} # {}{}", pair.first, value, comment, newline);
    }

    // Writes the value of a legacy .inp line with a VentusGen comment instead of
    // the inherited TurbSim one. The original comment is not deleted: it is kept
    // on the following line, prefixed with "TurbSim original:".
    inline void add_scalar_with_original(const TomlPair &pair, const std::string &line,
                                         const std::string_view replacement_comment, std::string &toml) {
        auto [value, comment] = extract_scalar(line);
        if (!value.empty() && value.front() != '"' && value.front() != '\'') {
            value = utils::normalize_fortran_exponent(std::move(value));
        }
        toml += fmt::format("{} = {} # {}{}", pair.first, value, replacement_comment, newline);
        if (!comment.empty()) { toml += fmt::format("# TurbSim original: {}{}", comment, newline); }
    }

    // Emits a legacy .inp entry that VentusGen does not implement as a comment
    // (the original text is preserved, but the key is not part of the TOML deck).
    inline void add_commented_original(const std::string_view key, const std::string &line, std::string &toml) {
        auto [value, comment] = extract_scalar(line);
        toml += fmt::format("# [TurbSim only, not implemented in VentusGen] {} = {}  # {}{}", key, value, comment,
                            newline);
    }

    inline std::string spaces_to_comma(const std::string_view str) {
        bool in_space = false;
        std::string out;
        // Replace consecutive whitespace with a single comma
        for (char c: str) {
            if (c == ' ' || c == '\t') {
                if (!in_space) {
                    out += ',';
                    in_space = true;
                }
            } else {
                out += c;
                in_space = false;
            }
        }
        return out;
    }
}

#endif // VENTUSGEN_COMPAT_COMPAT_UTILS_H
