#include "app_metrics.h"

#include <chrono>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#else
#include <sys/resource.h>
#include <unistd.h>
#endif

#include <fmt/format.h>

namespace ventusgen {
    std::string compiler_name()
    {
#if defined(__INTEL_COMPILER)
        return "Intel ICC";
#elif defined(__INTEL_LLVM_COMPILER)
        return "Intel ICX";
#elif defined(__clang__)
    #if defined(__apple_build_version__)
        return "AppleClang";
    #else
        return "LLVM Clang";
    #endif
#elif defined(__GNUC__)
        return "GCC";
#elif defined(_MSC_VER)
        return "MSVC";
#else
        return "Unknown Compiler";
#endif
    }

    std::string compiler_version()
    {
#if defined(__INTEL_COMPILER)
        return std::to_string(__INTEL_COMPILER);
#elif defined(__INTEL_LLVM_COMPILER)
        return std::to_string(__INTEL_LLVM_COMPILER);
#elif defined(__clang__)
        return std::to_string(__clang_major__) + "." +
               std::to_string(__clang_minor__) + "." +
               std::to_string(__clang_patchlevel__);
#elif defined(__GNUC__)
        return std::to_string(__GNUC__) + "." +
               std::to_string(__GNUC_MINOR__) + "." +
               std::to_string(__GNUC_PATCHLEVEL__);
#elif defined(_MSC_VER)
        return std::to_string(_MSC_VER / 100) + "." +
               std::to_string(_MSC_VER % 100) + "." +
               std::to_string(_MSC_FULL_VER % 100000);
#else
        return "Unknown Version";
#endif
    }

    AppMetrics::AppMetrics(): start_time_(std::chrono::steady_clock::now()) {

        fmt::println("Monitoring started...");

        fmt::println("{} v{}", app_name, app_version);
        fmt::println("Compiler: {} {}", compiler_name(), compiler_version());
        fmt::println("{} Copyright (c) IrisMeasure", app_name);
        fmt::println("License: Apache 2.0");
        fmt::println("This software is an independent C++ implementation of turbulence simulation algorithms.\n"
                     "Parts of it were translated or adapted from NREL's TurbSim Fortran source code.\n"
                     "The empirical coefficients in certain spectrum models are also taken from TurbSim directly.");
    }

    AppMetrics::~AppMetrics() {
        const auto end_time = std::chrono::steady_clock::now();
        const auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time_).count();

        fmt::println("\n========================================");
        fmt::println("Application Finished.");
        fmt::println("Total Time: {:.2f} s", static_cast<double>(duration_ms) / 1000.0);

        PrintPeakMemory();

        fmt::println("========================================");
    }

    void AppMetrics::PrintPeakMemory() {
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS pmc;
        if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) { const double peak_mb = static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0);
            fmt::println("Peak Memory: {:.2f} MiB", peak_mb);
        }
#else
        struct rusage rusage;
        if (getrusage(RUSAGE_SELF, &rusage) == 0) {
#if defined(__APPLE__) && defined(__MACH__)
        double peak_mb = static_cast<double>(rusage.ru_maxrss) / (1024.0 * 1024.0);
#else
        double peak_mb = static_cast<double>(rusage.ru_maxrss) / 1024.0;
#endif
            fmt::println("Peak Memory: {:.2f} MiB", peak_mb);
        }
#endif
    }
}
