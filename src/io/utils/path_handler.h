//
// PathHandler utility for managing target file paths with existence behavior
// and a companionship lock. Provides a factory method and access to the path.

#ifndef VENTUSGEN_IO_UTILS_PATH_HANDLER_H
#define VENTUSGEN_IO_UTILS_PATH_HANDLER_H

#include <filesystem>

#include "companionship_lock.h"
#include "../../result/result.h"

namespace ventusgen::io {
    // A placeholder, has not been implemented
    enum class FileExistBehavior
    {
        overwrite = 0,
        abort = 1,
    };

    class PathHandler
    {
    public:
        static Result<PathHandler> create(const std::filesystem::path& p, FileExistBehavior e = FileExistBehavior::overwrite);
        [[nodiscard]] const std::filesystem::path& target_path() const { return target_path_; }

    private:
        PathHandler(std::filesystem::path p, CompanionshipLock lock)
            : target_path_(std::move(p)), companion_lock_(std::move(lock)) {}

        std::filesystem::path target_path_;
        CompanionshipLock companion_lock_;
    };

}


#endif // VENTUSGEN_IO_UTILS_PATH_HANDLER_H
