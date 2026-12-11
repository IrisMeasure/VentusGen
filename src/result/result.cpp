#include "result.h"

#include <ranges>
#include <fmt/ranges.h>

#include <fmt/color.h>
#include <fmt/format.h>

namespace ventusgen {
    StatusAggregator::StatusAggregator() = default;

    // Checks if a fatal error has occurred
    bool StatusAggregator::has_fatal() const { return worst_severity == Severity::fatal; }

    // Prints messages for a specific severity level
    void StatusAggregator::report(Severity sev, const std::string &sep) const
    {
        // Skip if no messages exist for this severity
        if (messages[static_cast<int>(sev)].empty()) { return; }

        fmt::text_style ts = fmt::emphasis::bold;
        std::string_view title {};

        // Set title and color based on severity
        switch (sev) {
        case Severity::ok: {
            break;
        }
        case Severity::info: {
            title = "--- Info ---";
            break;
        }
        case Severity::warning: {
            title = "--- Warnings ---";
            ts |= fmt::fg(fmt::rgb(255,200,0));
            break;
        }
        case Severity::coercion: {
            title = "--- Implicit Conversions ---";
            ts |=  fmt::fg(fmt::terminal_color::magenta);
            break;
        }
        case Severity::fatal: {
            title = "--- Fatal Errors ---";
            ts |=  fmt::fg(fmt::rgb(220, 50, 50));
            break;
        }
        }

        fmt::print(stderr, ts, "{}\n", title);
        fmt::print(stderr, ts, "{}", get_message(sev, sep));
    }

    // Prints all non-empty severity levels
    void StatusAggregator::report(const std::string& in_level_sep, const std::string& btw_level_sep) const
    {
        for (size_t i = 0; i < messages.size(); ++i) {
            if (messages[i].empty()) { continue; }
            report(static_cast<Severity>(i), in_level_sep);
            fmt::print(stderr, "{}", btw_level_sep);
        }
    }

    // Joins messages for a specific severity into one string
    std::string StatusAggregator::get_message(Severity sev, const std::string& sep) const
    {
        const auto& msgs = messages[static_cast<int>(sev)];
        if (msgs.empty()) { return {}; }
        return fmt::format("{}", fmt::join(msgs, sep));
    }

    // Joins all non-empty severity levels into one string
    std::string StatusAggregator::get_message(const std::string& in_level_sep, const std::string& btw_level_sep) const
    {
        if (worst_severity == Severity::ok) return {};

        // Filter only non-empty message lists
        auto non_empty = messages | std::views::filter([](const std::vector<std::string>& vec) {
            return !vec.empty();
        });

        auto join_level = [&](const std::vector<std::string>& vec) {
            return fmt::join(vec, in_level_sep);
        };

        auto full_msg = non_empty | std::views::transform(join_level);
        return fmt::format("{}", fmt::join(full_msg, btw_level_sep));
    }

    // Outputs all messages and terminates the program if fatal
    void StatusAggregator::pronounce_verdict() const
    {
        report();
        if (worst_severity == Severity::fatal) {
            std::fflush(stdout);
            std::fflush(stderr);
            std::exit(EXIT_FAILURE);
        }
    }

    // Stores a message in the corresponding severity bucket
    void StatusAggregator::write_message_into(const std::string &msg, Severity sev)
    {
        messages[static_cast<int>(sev)].push_back(msg);
    }
}
