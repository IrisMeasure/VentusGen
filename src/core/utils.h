// General utilities for string manipulation (trim, case, split/join),
// .toml type extraction, file reading (with binary detection), datetime formatting,
// and thread count tuning.

#ifndef VENTUSGEN_CORE_UTILS_H
#define VENTUSGEN_CORE_UTILS_H

#include <algorithm>
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <ranges>
#include <string>
#include <string_view>
#include <thread>

#include <fmt/ranges.h>

#include "aliases.h"
#include "../result/result.h"

namespace ventusgen::utils {
    inline constexpr bool is_ascii_space(const char ch) noexcept
    {
        return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f' || ch == '\v';
    }

    inline constexpr char ascii_tolower(const char ch) noexcept { return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch + ('a' - 'A')) : ch; }

    inline constexpr char ascii_toupper(const char ch) noexcept { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - ('a' - 'A')) : ch; }

    inline std::string trim_whitespace(std::string_view s)
    {
        const auto start = std::ranges::find_if_not(s, is_ascii_space);
        const auto end = std::ranges::find_if_not(s | std::views::reverse, is_ascii_space).base();
        return start < end ? std::string(start, end) : "";
    }

    inline std::string trim_chars(const std::string_view s, const std::string_view chars = " \t\n\r")
    {
        const auto start = s.find_first_not_of(chars);
        if (start == std::string_view::npos) return "";
        const auto end = s.find_last_not_of(chars);
        return std::string(s.substr(start, end - start + 1));
    }

    // Fortran list-directed input accepts "D"/"d" exponents (e.g. 1.0D+01);
    // normalize them to "E" before C++ numeric parsing.
    inline std::string normalize_fortran_exponent(std::string s)
    {
        for (std::size_t i = 0; i < s.size(); ++i) {
            const char c = s[i];
            if (c != 'D' && c != 'd') continue;
            if (i == 0 || i + 1 >= s.size()) continue;
            const char prev = s[i - 1];
            const char next = s[i + 1];
            const bool prev_is_num = (prev >= '0' && prev <= '9') || prev == '.';
            const bool next_is_exp = (next >= '0' && next <= '9') || next == '+' || next == '-';
            if (prev_is_num && next_is_exp) { s[i] = 'E'; }
        }
        return s;
    }

    inline void to_lower(std::string& s) { std::ranges::transform(s, s.begin(), ascii_tolower); }

    inline void to_upper(std::string& s) { std::ranges::transform(s, s.begin(), ascii_toupper); }

    inline std::string to_lower_copy(const std::string_view s)
    {
        std::string result(s);
        to_lower(result);
        return result;
    }

    inline std::string to_upper_copy(const std::string_view s)
    {
        std::string result(s);
        to_upper(result);
        return result;
    }

    enum class TextCase: int
    {
        upper = 0,
        lower = 1,
        original = 2
    };

    inline std::string normalize(const std::string_view s,
                                 const TextCase text_case = TextCase::upper,
                                 const std::string_view extra_chars = "")
    {
        std::string result;
        if (extra_chars.empty()) { result = trim_whitespace(s); }
        else {
            static constexpr std::string_view ws = " \t\n\r\f\v";
            std::string chars_to_trim;
            chars_to_trim.reserve(ws.size() + extra_chars.size());
            chars_to_trim.append(ws);
            chars_to_trim.append(extra_chars);
            result = trim_chars(s, chars_to_trim);
        }
        if (text_case == TextCase::upper) { to_upper(result); }
        else if (text_case == TextCase::lower) { to_lower(result); }
        return result;
    }

    template <typename StringRange>
        requires std::ranges::range<StringRange>
        && std::convertible_to<std::ranges::range_value_t<StringRange>, std::string_view>
    std::string join_container(const StringRange& container)
    {
        fmt::memory_buffer out;
        auto it = std::ranges::begin(container);
        auto end = std::ranges::end(container);
        if (it != end) {
            fmt::format_to(std::back_inserter(out), R"("{}")", *it);
            ++it;
            for (; it != end; ++it) { fmt::format_to(std::back_inserter(out), R"(, "{}")", *it); }
        }
        return fmt::to_string(out);
    }

    inline std::vector<std::string> split_by_newline(const std::string& str)
    {
        auto view = str
            | std::views::filter([](char c) { return c != '\r'; })
            | std::views::split('\n')
            | std::views::transform([](auto&& rng) { return std::string(rng.begin(), rng.end()); });
        return {view.begin(), view.end()};
    }

}

namespace ventusgen::utils {
    inline real_t as_real(const TomlPair& tp)
    {
        if (std::holds_alternative<double>(tp.second)) { return static_cast<real_t>(std::get<double>(tp.second)); }
        assert(std::holds_alternative<int64>(tp.second));
        return static_cast<real_t>(std::get<int64>(tp.second));
    }

    inline std::optional<real_t> as_real_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<double>(tp.second)) { return static_cast<real_t>(std::get<double>(tp.second)); }
        if (std::holds_alternative<int64>(tp.second)) { return static_cast<real_t>(std::get<int64>(tp.second)); }
        return std::nullopt;
    }

    inline double as_double(const TomlPair& tp)
    {
        if (std::holds_alternative<double>(tp.second)) { return std::get<double>(tp.second); }
        assert(std::holds_alternative<int64>(tp.second));
        return static_cast<double>(std::get<int64>(tp.second));
    }

    inline std::optional<double> as_double_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<double>(tp.second)) { return std::get<double>(tp.second); }
        if (std::holds_alternative<int64>(tp.second)) { return static_cast<double>(std::get<int64>(tp.second)); }
        return std::nullopt;
    }

    inline int64 as_int(const TomlPair& tp)
    {
        assert(std::holds_alternative<int64>(tp.second));
        return std::get<int64>(tp.second);
    }

    inline std::optional<int64> as_int_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<int64>(tp.second)) { return std::get<int64>(tp.second); }
        return std::nullopt;
    }

    inline bool as_bool(const TomlPair& tp)
    {
        assert(std::holds_alternative<bool>(tp.second));
        return std::get<bool>(tp.second);
    }

    inline std::optional<bool> as_bool_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<bool>(tp.second)) { return std::get<bool>(tp.second); }
        return std::nullopt;
    }

    // Strings are converted to lowercase by default for subsequent comparisons.
    inline std::string as_string(const TomlPair& tp, const utils::TextCase tc = utils::TextCase::lower)
    {
        assert(std::holds_alternative<std::string>(tp.second));
        std::string result = utils::normalize(std::get<std::string>(tp.second), tc);
        return result;
    }

    // Note that the opt version does not accept automatic format conversion.
    inline std::optional<std::string> as_string_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<std::string>(tp.second)) { return std::get<std::string>(tp.second); }
        return std::nullopt;
    }

    inline const vec1d& as_array(const TomlPair& tp)
    {
        assert(std::holds_alternative<vec1d>(tp.second));
        return std::get<vec1d>(tp.second);
    }

    inline std::optional<vec1d> as_array_opt(const TomlPair& tp)
    {
        if (std::holds_alternative<vec1d>(tp.second)) { return std::get<vec1d>(tp.second); }
        return std::nullopt;
    }

    inline Status check_binary(std::string_view data)
    {
        if (data.empty()) {
            return {};
        }
        size_t non_printable = 0;

        for (const char c_raw : data) { const auto c = static_cast<unsigned char>(c_raw);
            // Identify non-printable characters, excluding common legal control characters.
            if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
                non_printable++;
            }
        }
        // If non-printable characters exceed 10%, treat the content as binary.
        if (non_printable > data.size() / 10) {
            return {Severity::fatal, "Content appears to be binary"};
        }
        return {};
    }

    inline Result<std::string> read_text(std::istream& is, size_t max_size = 64 * 1024 * 1024)
    {
        if (!is) { return Result<std::string>::error("Input stream is in invalid state."); }
        static constexpr size_t kib = 1024;
        static constexpr size_t chunk_size = 16 * kib; // Read 16KB at a time

        char buffer[chunk_size];
        std::string result;
        size_t total_read = 0;
        // First read: specifically for binary detection
        is.read(buffer, chunk_size);
        auto bytes_read = static_cast<size_t>(is.gcount());

        // Check the first chunk of data
        if (bytes_read > 0) {
            if (const auto bin_status = check_binary(std::string_view(buffer, bytes_read)); !bin_status) {
                return Result<std::string>::error(bin_status.message());
            }
            // If the check passes, append the first chunk to the result
            result.append(buffer, bytes_read);
            total_read += bytes_read;
        }
        // Continue reading the remaining part
        while (is.read(buffer, chunk_size) || is.gcount() > 0) {
            bytes_read = static_cast<size_t>(is.gcount());
            total_read += bytes_read;
            if (total_read > max_size) { return Result<std::string>::error("File exceeds maximum allowed size."); }
            result.append(buffer, bytes_read);
        }
        // Check whether the loop exited due to a read error (rather than normal EOF)
        if (is.bad()) { return Result<std::string>::error("Stream reading error (bad state)."); }
        return Result<std::string>::success(std::move(result));
    }

    inline Result<std::string> read_text(const std::filesystem::path& path)
    {
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs.is_open()) { return Result<std::string>::error("Cannot open file: " + path.string()); }

        auto result = read_text(ifs);
        if (!result) { return Result<std::string>::error(fmt::format("Cannot read file: {}. {}", path.string(), result.message())); }

        return result;
    }


    struct Datetime
    {
        std::string date{};
        std::string time{};
    };

    inline Datetime get_datetime()
    {
        const auto now = std::chrono::system_clock::now();
        const auto time_t_now = std::chrono::system_clock::to_time_t(now);
        std::tm tm_buf{};
        bool time_ok = false;
#ifdef _WIN32
        time_ok = (localtime_s(&tm_buf, &time_t_now) == 0);
#else
        time_ok = (localtime_r(&time_t_now, &tm_buf) != nullptr);
#endif
        if (!time_ok) { return {"Invalid-Date", "Invalid-Time"}; }
        static const char* months[] = {
            "Jan", "Feb", "Mar", "Apr", "May", "Jun",
            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
        };
        char date[64], time[64];
        std::snprintf(date, sizeof(date), "%02d-%s-%04d",
                      tm_buf.tm_mday,
                      months[tm_buf.tm_mon],
                      tm_buf.tm_year + 1900);
        std::snprintf(time, sizeof(time), "%02d:%02d:%02d",
                      tm_buf.tm_hour,
                      tm_buf.tm_min,
                      tm_buf.tm_sec);
        return {.date = date, .time = time};
    }

    inline unsigned int get_actual_threads(const unsigned int n_threads, const unsigned int tasks)
    {
        // 1. Get the hardware concurrency count, handling the case where detection fails and returns 0
        unsigned int hw_threads = std::thread::hardware_concurrency();
        if (hw_threads == 0) { hw_threads = 1; }

        // 2. Determine the final number of threads to use based on the provided n_threads
        unsigned int actual_threads;
        if (n_threads == 0) { actual_threads = hw_threads; }
        else { actual_threads = std::min(n_threads, hw_threads); }

        if (actual_threads > tasks) { actual_threads = tasks; }
        if (actual_threads == 0) { actual_threads = 1; }
        return actual_threads;
    }
}

#endif // VENTUSGEN_CORE_UTILS_H
