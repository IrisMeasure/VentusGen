// Support structures for output.

#ifndef VENTUSGEN_IO_OUTPUT_OUTPUT_CONTEXT_H
#define VENTUSGEN_IO_OUTPUT_OUTPUT_CONTEXT_H

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <Eigen/Core>

#include "../../core/aliases.h"
#include "../../core/app_metrics.h"
#include "../../resolver/specs.h"
#include "../../process/grid/grid_topology.h"
#include "../../process/grid/spectral_grid.h"
#include "../../process/grid/velocity_layout.h"


namespace ventusgen::io {
    struct OutputContext {
        const grid::SpectralGrid &spectral_grid;
        const grid::GridTopology &grid;
        const grid::VelocityLayout &velocity_layout;
        const Eigen::Ref<const MatrixXr> vel_ts;
        // Resolved input specs: the writers below read only values from these and
        // never touch the raw input tables.
        const resolver::ModelSpec &model;
        const resolver::ProfileSpec &profile;
        const resolver::MetSpec &met;
        const std::optional<resolver::IecSpec> &iec;
        const resolver::RngSpec &rng;
        const AppMetrics &app_metrics;
    };

    struct WriteBundle {
        struct FileEntry {
            std::filesystem::path temp_path;
            std::filesystem::path target_path;
            std::ofstream stream;
        };
        std::vector<FileEntry> files;

        void close() {
            for (auto &[temp_path, target_path, stream] : files) {
                stream.close();
            }
        }

        void remove_temp_path()
        {
            for (auto &[temp_path, target_path, stream] : files) {
                std::error_code rm_ec;
                std::filesystem::remove(temp_path, rm_ec);
            }
        }

        void cleanup() {
            close();
            remove_temp_path();
        }

        bool fail()
        {
            return std::ranges::any_of(files, [](const auto &item) {
                return item.stream.fail();
            });
        }
    };

    template <typename T>
    requires (std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> && !requires (const T& t) { typename T::value_type; { t.data() }; })
    inline void write_binary(std::ostream& out, const T& value) {
        out.write(reinterpret_cast<const char*>(&value), sizeof(T));
    }

    template <typename T>
    requires requires (const T& t) {
        typename T::value_type;
        { t.data() };
        requires std::convertible_to<decltype(t.data()), const void*>;
    } && std::is_trivially_copyable_v<typename T::value_type>
    inline void write_binary(std::ostream& out, const T& arr) {
        const auto byte_count = static_cast<std::streamsize>(sizeof(typename T::value_type) * arr.size());
        out.write(reinterpret_cast<const char*>(arr.data()), byte_count);
    }

    inline void write_binary(std::ostream& out, const std::string& str) {
        out.write(str.data(), static_cast<std::streamsize>(str.length()));
    }

    template <typename T>
    requires std::is_trivially_copyable_v<T>
    inline void write_binary(std::ostream& out, const T* data, const size_t count)
    {
        const auto byte_count = static_cast<std::streamsize>(sizeof(T) * count);
        out.write(reinterpret_cast<const char*>(data), byte_count);
    }
}

#endif // VENTUSGEN_IO_OUTPUT_OUTPUT_CONTEXT_H
