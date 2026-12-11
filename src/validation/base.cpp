//
// Validation helpers for TOML input parameters.
// Provides functions to format parameter messages and to validate or warn
// about single and paired parameters using predicates.
// Main functions: validate, validate_if, warn, warn_if, and when.

#include "base.h"

#include <filesystem>
#include <functional>
#include <ranges>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include <fmt/color.h>
#include <fmt/format.h>
#include <fmt/ranges.h>

#include "../predicate/predicate.h"
#include "../io/input/input_parameters.h"

namespace ventusgen::validation {
    static std::string to_readable_string(const TomlVariant& variant)
    {
        return std::visit([]<typename T>(const T& v) -> std::string {
            if constexpr (std::is_same_v<T, std::monostate>) { return "<invalid/empty>"; }
            else if constexpr (std::is_same_v<T, std::string>) { return fmt::format("\"{}\"", v); }
            else if constexpr (std::is_same_v<T, int64>) { return fmt::format("{}", v); }
            else if constexpr (std::is_same_v<T, double>) { return fmt::format("{:.2f}", v); }
            else if constexpr (std::is_same_v<T, bool>) { return v ? "true" : "false"; }
            else if constexpr (std::is_same_v<T, vec1d>) { return fmt::format("[{}]", fmt::join(v, ", ")); }
            else { return fmt::to_string(v); }
        }, variant);
    }

    static std::string format_msg(std::string_view msg, const TomlPair& param_pair)
    {
        return fmt::format("[{}] == {}; {}", param_pair.first, to_readable_string(param_pair.second), msg);
    }

    static std::string format_msg(std::string_view msg, const TomlPair& param_pair0, const TomlPair& param_pair1)
    {
        return fmt::format("[{}] == {}, [{}] == {}; {}",
            param_pair0.first, to_readable_string(param_pair0.second),
            param_pair1.first, to_readable_string(param_pair1.second), msg);
    }

    Predicate<std::string> is_existing_file()
    {
        return [](const std::string& path_str) {
            if (path_str.empty()) return false;
            std::error_code ec;
            if (!std::filesystem::exists(path_str, ec) || ec) { return false; }
            return std::filesystem::is_regular_file(path_str, ec) && !ec;
        };
    }

    Predicate<std::string> is_dir()
    {
        return [](const std::string& path_str) {
            if (path_str.empty()) return false;
            std::error_code ec;
            if (!std::filesystem::exists(path_str, ec)) { return false; }
            return std::filesystem::is_directory(path_str, ec) && !ec;
        };
    }

    [[nodiscard]] Status validate(const TomlPair &param_pair,
                                            const VPred& pred,
                                            std::string_view err_message)
    {
        if (!pred.check(param_pair.second)) {
            return {Severity::fatal, format_msg(err_message, param_pair)};
        }
        return {Severity::ok, {}};
    }

    [[nodiscard]] Status validate_if(const bool condition, const TomlPair &param_pair,
                                            const VPred& pred,
                                            std::string_view err_message)
    {
        return condition ? validate(param_pair, pred, err_message) : Status{Severity::ok, {}};
    }

    [[nodiscard]] Status validate(const TomlPair &param_pair0,
                                    const TomlPair &param_pair1,
                                    const BVPred& pred,
                                    std::string_view err_message)
    {
        if (!pred.check(param_pair0.second, param_pair1.second))
            return {Severity::fatal, format_msg(err_message, param_pair0, param_pair1)};
    return {Severity::ok, {}};
    }

    [[nodiscard]] Status validate_if(bool condition, const TomlPair &param_pair0,
                                const TomlPair &param_pair1,
                                const BVPred& pred,
                                std::string_view err_message)
    {
        return condition ? validate(param_pair0, param_pair1, pred, err_message) : Status{Severity::ok, {}};
    }

    [[nodiscard]] Status warn(const TomlPair &param_pair,
                                        const VPred& pred,
                                        std::string_view warn_message,
                                        const Severity sev)
    {
        if (pred.check(param_pair.second)) { return {sev, format_msg(warn_message, param_pair)}; }
        return {Severity::ok, {}};
    }

    [[nodiscard]] Status warn(const TomlPair &param_pair0,
                                    const TomlPair &param_pair1,
                                    const BVPred& pred,
                                    std::string_view warn_message,
                                    const Severity sev)
    {
        if (pred.check(param_pair0.second, param_pair1.second))
            { return {sev, format_msg(warn_message, param_pair0, param_pair1)}; }
        return {Severity::ok, {}};
    }


    [[nodiscard]] Status warn_if(const bool condition, const TomlPair &param_pair,
                                        const VPred& pred,
                                        std::string_view warn_message, const Severity sev)
    {
        return condition ? warn(param_pair, pred, warn_message, sev) : Status{Severity::ok, {}};
    }

    [[nodiscard]] Status warn_if(const bool condition, const TomlPair &param_pair0, const TomlPair &param_pair1,
                                    const BVPred& pred,
                                    std::string_view warn_message, const Severity sev)
    {
        return condition ? warn(param_pair0, param_pair1, pred, warn_message, sev) : Status{Severity::ok, {}};
    }

    // Trigger a warning when the bool condition is true.
    // todo: This overload is too misleading. It should be rewritten.
    [[nodiscard]] Status warn_if(const bool condition, const TomlPair &param_pair,
                                           std::string_view warn_message, const Severity sev)
    {
        const auto& warning = Status{sev, format_msg(warn_message, param_pair)};
        const auto& ok = Status{Severity::ok, {}};
        return condition ? warning : ok;
    }

    bool when(const TomlPair &param_pair, const VPred& pred)
    {
        return pred.check(param_pair.second);
    }
}
