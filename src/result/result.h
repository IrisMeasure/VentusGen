// Defines the application's error handling and diagnostic logging framework.
// Includes the monadic Result<T> type and aggregators for collecting execution statuses.

#ifndef VENTUSGEN_RESULT_RESULT_H
#define VENTUSGEN_RESULT_RESULT_H

#include <array>
#include <cassert>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#include <stdexcept>
#endif

#include <fmt/format.h>

namespace ventusgen {
    // Severity levels for error reporting
    enum class Severity : int
    {
        ok = 0,
        info = 1,
        warning = 2,
        coercion = 3,
        fatal = 4,
    };

    constexpr int n_sev_levels = 5;

    // Represents the error state and message
    struct Status
    {
        Severity sev = Severity::ok;
        std::string msg{};

        [[nodiscard]] const std::string& message() const { return msg; }
        [[nodiscard]] Severity severity() const { return sev; }

        // Returns true if not fatal
        explicit operator bool() const
        {
            return sev < Severity::fatal;
        }

        // Merges another status into this one (higher severity wins)
        void merge(const Status& other) {
            if (other.sev > sev) {
                sev = other.sev;
            }
            if (!other.msg.empty() && other.msg != msg) {
                if (!msg.empty()) msg += "; ";
                msg += other.msg;
            }
        }
    };

    // Exception thrown on invalid result access
    class bad_result_access : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

    // A monadic container for a value or an error status
    template <typename T>
        requires std::is_object_v<T>
    class [[nodiscard]] Result
    {
        template <typename U>
        requires std::is_object_v<U>
        friend class Result;

        std::optional<T> val {};
        Status stat {};
        Result(Status s) : val(std::nullopt), stat(std::move(s)) { }
        Result(T v, Status s) : val(std::move(v)), stat(std::move(s))
        {
            assert(stat && "Invariant violated: Result with value must not have a fatal status!");
        }
    public:
        // Factory methods
        static Result success(T v, Status stat = {Severity::ok, ""}) {
            assert(stat.sev != Severity::fatal && "success() cannot have fatal severity!");
            return {std::move(v), std::move(stat)};
        }

        static Result null_success(Status stat = {Severity::ok, ""}) {
            assert(stat.sev != Severity::fatal && "null_success() cannot have fatal severity!");
            return {std::move(stat)};
        }

        static Result error(Status stat = {Severity::fatal, ""}) {
            return {std::move(stat)};
        }

        static Result error(std::string msg) {
            return Status{Severity::fatal, std::move(msg)};
        }

        // Boolean and status accessors
        explicit operator bool() const { return has_value();; }
        [[nodiscard]] const std::string& message() const { return stat.msg; }
        [[nodiscard]] Severity severity() const { return stat.sev; }
        [[nodiscard]] Status status() const { return stat; }

        [[nodiscard]] bool is_error() const { return stat.sev == Severity::fatal; }
        [[nodiscard]] bool is_success() const { return stat.sev < Severity::fatal; }

        [[nodiscard]] Status& result() { return stat; }
        [[nodiscard]] const Status& result() const { return stat; }

        // Functional transformation (maps value)
        template <typename F>
        auto transform(F&& f) const & -> Result<std::invoke_result_t<F, const T&>>
        {
            using U = std::invoke_result_t<F, const T&>;
            if (has_value()) { return Result<U>(std::invoke(std::forward<F>(f), *val), stat); }
            return Result<U>(stat);
        }

        template <typename F>
        auto transform(F&& f) && -> Result<std::invoke_result_t<F, T>> {
            using U = std::invoke_result_t<F, T>;
            if (has_value()) {
                return Result<U>(std::invoke(std::forward<F>(f), std::move(*val)), std::move(stat));
            }
            return Result<U>(std::move(stat));
        }

        // Monadic bind (chains operations)
        template <typename F>
        auto and_then(F&& f) const & -> std::invoke_result_t<F, const T&>
        {
            if (has_value()) {
                auto res = std::invoke(std::forward<F>(f), *val);
                res.result().merge(stat);
                return res;
            }
            return std::invoke_result_t<F, const T&>(stat);
        }

        template <typename F>
        auto and_then(F&& f) && -> std::invoke_result_t<F, T> {
            if (has_value()) {
                auto res = std::invoke(std::forward<F>(f), std::move(*val));
                res.result().merge(std::move(stat));
                return res;
            }
            return std::invoke_result_t<F, T>(std::move(stat));
        }

        // Error recovery
        template <typename F>
        auto or_else(F&& f) const & -> Result
        {
            if (!has_value()) { return std::invoke(std::forward<F>(f), stat); }
            return *this;
        }

        template <typename F>
        auto or_else(F&& f) && -> Result {
            if (!has_value()) { return std::invoke(std::forward<F>(f), std::move(stat)); }
            return std::move(*this);
        }

        // Terminate program on fatal error
        [[noreturn]] void exit(const std::string_view context = "") const
        {
            std::string full_msg;
            if (!context.empty()) {
                full_msg = fmt::format("Fatal:\n    {}: {}", context, stat.msg);
            } else {
                full_msg = fmt::format("Fatal:\n    {}", stat.msg);
            }
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
            throw bad_result_access(full_msg);
#else
            fmt::print(stderr, "{}", full_msg);
            std::fflush(stdout);
            std::fflush(stderr);
            std::quick_exit(EXIT_FAILURE);
#endif
        }

        // Accessors with fallback
        template <typename U>
        [[nodiscard]] T value_or(U&& default_value) const &
        {
            return has_value() ? *val : std::forward<U>(default_value);
        }

        template <typename U>
        [[nodiscard]] T value_or(U&& default_value) &&
        {
            return has_value() ? std::move(*val) : std::forward<U>(default_value);
        }

        // Unsafe accessors (calls exit() if error)
        [[nodiscard]] T& unwrap() &
        {
            if (!has_value()) { this->exit(); }
            return *val;
        }

        [[nodiscard]] const T& unwrap() const &
        {
            if (!has_value()) { this->exit(); }
            return *val;
        }

        [[nodiscard]] T unwrap() && {
            if (!has_value()) { this->exit(); }
            T ret = std::move(*val);
            val.reset();
            return ret;
        }

        [[nodiscard]] T& expect(const std::string_view context) &
        {
            if (!has_value()) { this->exit(context); }
            return *val;
        }

        [[nodiscard]] const T& expect(const std::string_view context) const &
        {
            if (!has_value()) { this->exit(context); }
            return *val;
        }

        [[nodiscard]] T expect(const std::string_view context) && {
            if (!has_value()) { this->exit(context); }
            T ret = std::move(*val);
            val.reset();
            return ret;
        }

        // Side-effecting observation
        template <typename F>
        Result& inspect(F&& f) & {
            if (has_value()) {
                f(std::as_const(*val));
            }
            return *this;
        }

        template <typename F>
        const Result& inspect(F&& f) const & {
            if (has_value()) {
                f(std::as_const(*val));
            }
            return *this;
        }

        template <typename F>
        Result&& inspect(F&& f) && {
            if (has_value()) {
                f(std::as_const(*val));
            }
            return std::move(*this);
        }

        [[nodiscard]] bool has_value() const { return val.has_value(); }
        T& operator*() & noexcept { return *val; }
        const T& operator*() const & noexcept { return *val; }
        T&& operator*() && noexcept { return std::move(*val); }
        T* operator->() noexcept { return &*val; }
        const T* operator->() const noexcept { return &*val; }
    };

    // Concept to ensure type can be used in StatusAggregator
    template <typename T>
    concept ResultLike = requires(const T& t)
    {
        { t.severity() } -> std::convertible_to<Severity>;
        { t.message() } -> std::convertible_to<std::string>;
    };

    // Accumulates and reports various Statuses
    class StatusAggregator
    {
        std::array<std::vector<std::string>, static_cast<size_t>(n_sev_levels)> messages{};
        Severity worst_severity = Severity::ok;

    public:
        explicit StatusAggregator();

        [[nodiscard]] bool has_fatal() const;
        void report(Severity sev, const std::string& sep = "\n\n") const;
        void report(const std::string& in_level_sep = "\n\n", const std::string& btw_level_sep = "\n\n\n") const;
        [[nodiscard]] std::string get_message(Severity sev, const std::string& sep = "\n\n") const;
        [[nodiscard]] std::string get_message(const std::string& in_level_sep = "\n\n", const std::string& btw_level_sep = "\n\n\n") const;
        void pronounce_verdict() const;

        template <ResultLike Res>
        void add(const Res& r)
        {
            if (r.severity() == Severity::ok) return;
            write_message_into(r.message(), r.severity());
            if (r.severity() > worst_severity) { worst_severity = r.severity(); }
        }

        template <ResultLike Res>
        StatusAggregator& operator+=(const Res& r)
        {
            add(r);
            return *this;
        }

    private:
        void write_message_into(const std::string& msg, Severity sev);
    };

    // Accumulates Results (maintaining both values and statuses)
    template <typename T>
        requires std::is_object_v<T>
    class [[nodiscard]] ResultAggregator
    {
        StatusAggregator stat_agg{};
        std::vector<std::optional<T>> vals{};

    public:
        explicit ResultAggregator() = default;
        [[nodiscard]] bool has_fatal() const { return stat_agg.has_fatal(); }

        void report(const std::string& in_level_sep = "\n\n", const std::string& btw_level_sep = "\n\n\n") const
        {
            stat_agg.report(in_level_sep, btw_level_sep);
        }

        void report(Severity sev, const std::string& sep = "\n\n") const { stat_agg.report(sev, sep); }
        [[nodiscard]] std::string get_message(Severity sev, const std::string& sep = "\n\n") const { return stat_agg.get_message(sev, sep); }

        [[nodiscard]] std::string get_message(const std::string& in_level_sep = "\n\n",
                                              const std::string& btw_level_sep = "\n\n\n")
        const { return stat_agg.get_message(in_level_sep, btw_level_sep); }

        void pronounce_verdict() const { stat_agg.pronounce_verdict(); }

        void add(const Result<T>& r)
        {
            stat_agg.add(r);
            if (r.has_value()) { vals.emplace_back(*r); }
            else { vals.emplace_back(std::nullopt); }
        }

        void add(Result<T>&& r)
        {
            stat_agg.add(r);
            if (r.has_value()) { vals.emplace_back(std::move(*r)); }
            else { vals.emplace_back(std::nullopt); }
        }

        [[nodiscard]] const std::vector<std::optional<T>>& values() const { return vals; }
    };
}

#endif // VENTUSGEN_RESULT_RESULT_H
