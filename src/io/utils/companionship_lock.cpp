// Locks a specified file to synchronize across processes.
// try_lock() is non-blocking; lock held until unlock() or destruction.
//
// POSIX: unlinking the lock file in unlock() is racy. Another process can
// flock the old inode after our close, before the unlink, and a third can then
// create and lock a new file at the same path. Accepted to avoid stale .lock
// files. Windows is not affected: the file is opened with no sharing and
// FILE_FLAG_DELETE_ON_CLOSE.

#include "companionship_lock.h"

namespace ventusgen::io {
    CompanionshipLock::CompanionshipLock(CompanionshipLock&& other) noexcept
        : lock_path_(std::move(other.lock_path_))
          , handle_(other.handle_)
    {
        other.lock_path_.clear();
        other.handle_ = platform::invalid_handle;
    }

    CompanionshipLock& CompanionshipLock::operator=(CompanionshipLock&& other) noexcept
    {
        if (this != &other) {
            unlock();
            lock_path_ = std::move(other.lock_path_);
            handle_ = other.handle_;

            other.lock_path_.clear();
            other.handle_ = platform::invalid_handle;
        }
        return *this;
    }

    bool CompanionshipLock::try_lock(const std::filesystem::path& target_file, std::string& err_msg) noexcept
    {
        unlock();
        auto potential_path = target_file.parent_path() / ("." + target_file.filename().string() + ".lock");
        handle_ = platform::try_acquire_lock(potential_path.string(), err_msg);
        if (handle_ == platform::invalid_handle) {
            err_msg += " on " + target_file.string();
            return false;
        }
        lock_path_ = std::move(potential_path.string());
        return true;
    }

    void CompanionshipLock::unlock() noexcept
    {
        if (handle_ != platform::invalid_handle) {
            platform::release_lock(handle_);
            handle_ = platform::invalid_handle;
        }
        if (!lock_path_.empty()) {
            std::error_code ec;
            std::filesystem::remove(lock_path_, ec);
            lock_path_.clear();
        }
    }
}
