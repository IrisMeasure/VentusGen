// Locks a specified file to synchronize across processes.
// try_lock() is non-blocking; lock held until unlock() or destruction.
//
// POSIX: unlinking the lock file in unlock() is racy. Another process can
// flock the old inode after our close, before the unlink, and a third can then
// create and lock a new file at the same path. Accepted to avoid stale .lock
// files. Windows is not affected: the file is opened with no sharing and
// FILE_FLAG_DELETE_ON_CLOSE.


#ifndef VENTUSGEN_IO_UTILS_COMPANIONSHIP_LOCK_H
#define VENTUSGEN_IO_UTILS_COMPANIONSHIP_LOCK_H

#include <filesystem>
#include <string>

#include "platform.h"

namespace ventusgen::io {
    class CompanionshipLock
    {
    public:
        CompanionshipLock() = default;
        ~CompanionshipLock() noexcept { unlock(); }
        CompanionshipLock(const CompanionshipLock&) = delete;
        CompanionshipLock& operator=(const CompanionshipLock&) = delete;
        CompanionshipLock(CompanionshipLock&& other) noexcept;
        CompanionshipLock& operator=(CompanionshipLock&& other) noexcept;

        bool try_lock(const std::filesystem::path& target_file, std::string& err_msg) noexcept;
        void unlock() noexcept;

    private:
        std::string lock_path_;
        platform::native_handle handle_ = platform::invalid_handle;
    };
}

#endif // VENTUSGEN_IO_UTILS_COMPANIONSHIP_LOCK_H
