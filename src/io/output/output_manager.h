// `OutputManager` manages simulation output file I/O. Supports multiple formats,
// uses temp files + atomic rename for safety, and aggregates write statuses.

#ifndef VENTUSGEN_IO_OUTPUT_OUTPUT_MANAGER_H
#define VENTUSGEN_IO_OUTPUT_OUTPUT_MANAGER_H

#include <array>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include "output_context.h"
#include "../../core/enums.h"
#include "../../resolver/specs.h"
#include "../../result/result.h"
#include "../utils/path_handler.h"

namespace ventusgen::io {

    class OutputManager
    {
    public:
        OutputManager() = default;
        static Result<OutputManager> init(const resolver::OutputSpec& output, const std::filesystem::path& input_path);
        [[nodiscard]] Result<std::filesystem::path> get_target_path(FileFormat type, size_t idx = 0) const;
        [[nodiscard]] bool has_file(FileFormat type) const;

        OutputManager(const OutputManager&) = delete;
        OutputManager& operator=(const OutputManager&) = delete;
        OutputManager(OutputManager&&) noexcept = default;
        OutputManager& operator=(OutputManager&&) noexcept = default;
        ~OutputManager() = default;

        void write_before_affine(const OutputContext& ctx) const;
        void write(const OutputContext &ctx) const;

        StatusAggregator init_reporter {};
        mutable StatusAggregator output_reporter {};

        template <typename WriterFn>
        static Status write_safely(WriterFn writer_fn, WriteBundle &bundle, const OutputContext &ctx) noexcept
        {
            if (bundle.files.empty()) { return {}; }

            Status write_stat = writer_fn(bundle, ctx);
            if (write_stat.sev == Severity::fatal) {
                bundle.cleanup();
                return write_stat;
            }

            bundle.close();
            if (bundle.fail()) {
                bundle.remove_temp_path();
                return {Severity::fatal, "Failed to flush data to temp file (disk full or I/O error)."};
            }

            std::string rename_msg {};
            for (auto &[temp_path, target_path, stream] : bundle.files) {
                std::error_code ec;
                std::filesystem::rename(temp_path, target_path, ec);
                if (ec) {
                    rename_msg += fmt::format("Failed to rename temp file to target: {}. \n"
                                              "Good news! Your data are safely stored in the temp file {}.\n"
                                              "You can rename it manually.", ec.message(), temp_path.string());
                }
            }

            if (rename_msg.empty()) {
                return {};
            }
            return {Severity::warning, rename_msg};
        }

    private:
        using WriterFnPtr = Status (*)(WriteBundle&, const OutputContext&);
        // Private helper
        void write_formats(std::initializer_list<std::pair<FileFormat, WriterFnPtr>> entries,
                                          const OutputContext& ctx) const;

        struct OutputRequirement {
            FileFormat type;
            std::filesystem::path path;
            FileExistBehavior behavior;
        };

        std::array<std::vector<PathHandler>, static_cast<size_t>(n_output_formats)> active_handlers_{};
        static std::vector<OutputRequirement> build_requirements(const resolver::OutputSpec& output, const std::filesystem::path& input_path);
        static std::filesystem::path generate_temp_filepath(const std::filesystem::path& target_path) noexcept;
        static Result<WriteBundle> make_bundle(const std::vector<PathHandler>& handlers);
    };
}

#endif // VENTUSGEN_IO_OUTPUT_OUTPUT_MANAGER_H
