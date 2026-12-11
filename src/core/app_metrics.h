// Defines the AppMetrics class to track runtime duration, peak memory, and compiler information.

#ifndef VENTUSGEN_CORE_APP_METRICS_H
#define VENTUSGEN_CORE_APP_METRICS_H

#include <chrono>
#include <string>
#include <string_view>

namespace ventusgen {
    // Compiler identification, shared by the startup banner and `--version`.
    // Free functions so that --version can report it without constructing an
    // AppMetrics instance (whose constructor prints the banner).
    std::string compiler_name();
    std::string compiler_version();

    class AppMetrics {
    private:
        std::chrono::steady_clock::time_point start_time_;

    public:
        AppMetrics();
        ~AppMetrics();
        AppMetrics(const AppMetrics&) = delete;
        AppMetrics& operator=(const AppMetrics&) = delete;
        AppMetrics(AppMetrics&&) = delete;
        AppMetrics& operator=(AppMetrics&&) = delete;

        static constexpr std::string_view app_name = "VentusGen";
#ifndef VENTUSGEN_VERSION
#define VENTUSGEN_VERSION "0.0.0-dev"
#endif
        static constexpr std::string_view app_version = VENTUSGEN_VERSION;

    private:
        static void PrintPeakMemory();
    };
}

#endif // VENTUSGEN_CORE_APP_METRICS_H
