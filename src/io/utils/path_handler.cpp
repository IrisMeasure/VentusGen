//
// Path handler implementation for creating file paths and handling existing files.
// Provides PathHandler::create, which checks file locks, existence, and directory writability.

#include "path_handler.h"

#include <fmt/format.h>

namespace ventusgen::io {
    using PathResult = Result<PathHandler>;
    namespace fs = std::filesystem;

    PathResult PathHandler::create(const fs::path &p, const FileExistBehavior e) {
        std::string err_msg;
        CompanionshipLock lock;
        if (!lock.try_lock(p, err_msg)) { return PathResult::error(err_msg); }

        if (std::error_code ec; fs::exists(p, ec)) {
            if (platform::is_target_file_in_use(p, err_msg)) {
                const auto msg = err_msg.empty()
                    ? fmt::format("File is locked by another process (e.g., Excel): {}", p.string())
                    : fmt::format("{} on {}", err_msg, p.string());
                return PathResult::error(msg);
            }

            if (e == FileExistBehavior::abort) {
                return PathResult::error(
                    fmt::format("File already exists and overwrite is disabled: {}", p.string())
                );
            }

            return PathResult::success(
                PathHandler(p, std::move(lock)),
                {Severity::warning, fmt::format("File exists and will be overwritten: {}", p.string())}
            );
        }

        // If file does not exist
        fs::path dir = p.parent_path();
        if (dir.empty()) dir = ".";

        if (!platform::is_directory_writable(dir, err_msg)) {
            return PathResult::error(
                fmt::format("Directory not writable: {} ({})", dir.string(), err_msg)
            );
        }
        return PathResult::success(PathHandler(p, std::move(lock)));
    }
}
