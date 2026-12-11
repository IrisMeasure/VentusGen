// Platform-specific file locking and filesystem utility helpers.
// Provides try_acquire_lock, release_lock, and file/directory state checks.

#include "platform.h"


#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include <cerrno>
#include <cstring>
#endif

#include <filesystem>

namespace platform {
    namespace fs = std::filesystem;
    native_handle try_acquire_lock(const std::string& lock_path, std::string& err_msg) noexcept
    {
#ifdef _WIN32
        const fs::path p(lock_path);
        const auto wpath = p.c_str();

        HANDLE h = CreateFileW(
            wpath,
            GENERIC_WRITE,
            0,
            nullptr,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE,
            nullptr
        );
        if (h == INVALID_HANDLE_VALUE) {
            if (const DWORD os_err = GetLastError(); os_err == ERROR_SHARING_VIOLATION || os_err == ERROR_ACCESS_DENIED) {
                err_msg = "Locked by another instance";
            }
            else { err_msg = "OS Error " + std::to_string(os_err); }
            return invalid_handle;
        }

        return reinterpret_cast<native_handle>(h);
#else
        int fd = open(lock_path.c_str(), O_RDWR | O_CREAT, 0600);
        if (fd < 0) {
            err_msg = "Failed to open lock file: " + std::string(strerror(errno));
            return invalid_handle;
        }
        if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
            close(fd);
            if (errno == EWOULDBLOCK) { err_msg = "Locked by another instance"; }
            else { err_msg = "Failed to lock: " + std::string(strerror(errno)); }
            return invalid_handle;
        }
        return static_cast<native_handle>(fd);
#endif
    }

    void release_lock(native_handle handle) noexcept
    {
        if (handle == invalid_handle) return;
#ifdef _WIN32
        CloseHandle(reinterpret_cast<HANDLE>(handle));
#else
        close(static_cast<int>(handle));
#endif
    }

    // Probe whether another process holds the target file exclusively
    // (brief probe, released immediately).
    bool is_file_locked_by_others(const fs::path& file, std::string& err_msg) noexcept
    {
#ifdef _WIN32
        HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD os_err = GetLastError();
            if (os_err == ERROR_SHARING_VIOLATION || os_err == ERROR_LOCK_VIOLATION) { return true; }
            err_msg = "OS Error " + std::to_string(os_err);
            return true; // Conservative: treat unknown errors as locked too
        }
        CloseHandle(h);
        return false;
#else
        int fd = open(file.c_str(), O_RDWR);
        if (fd < 0) {
            if (errno == EACCES || errno == EAGAIN) return true;
            err_msg = strerror(errno);
            return true;
        }
        if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
            close(fd);
            if (errno == EWOULDBLOCK) return true;
            err_msg = strerror(errno);
            return true;
        }
        flock(fd, LOCK_UN);
        close(fd);
        return false;
#endif
    }

    bool is_target_file_in_use(const fs::path& file, std::string& err_msg) noexcept
    {
#ifdef _WIN32
        // Windows: use the OS's mandatory locking by attempting an exclusive open.
        HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD os_err = GetLastError();
            if (os_err == ERROR_SHARING_VIOLATION || os_err == ERROR_LOCK_VIOLATION) {
                err_msg = "File is in use by another process";
                return true;
            }
            return true; // Conservative: treat unknown errors as locked too
        }
        CloseHandle(h);
        return false;
#else
        int fd = open(file.c_str(), O_RDWR);
        if (fd < 0) {
            // If the file doesn't exist (open returns ENOENT), it's not in use.
            if (errno == ENOENT) return false;
            return true; // Any other error: conservatively treat as in use.
        }
        if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
            close(fd);
            if (errno == EWOULDBLOCK) {
                err_msg = "File is locked by another process (advisory)";
                return true;
            }
            return true;
        }
        // Probe succeeded — release immediately so we don't block subsequent operations.
        flock(fd, LOCK_UN);
        close(fd);
        return false;
#endif
    }

    // Check whether the directory is writable (most accurate test: actually create a temporary file).
    bool is_directory_writable(const fs::path& dir, std::string& err_msg) noexcept
    {
        const std::string test_name = ".write_test_" + std::to_string(
#ifdef _WIN32
            GetCurrentProcessId()
#else
            getpid()
#endif
        ) + ".tmp";
        fs::path test_path = dir / test_name;

#ifdef _WIN32
        HANDLE h = CreateFileW(test_path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            err_msg = "OS Error " + std::to_string(GetLastError());
            return false;
        }
        CloseHandle(h);
        DeleteFileW(test_path.c_str());
        return true;
#else
        int fd = open(test_path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) {
            err_msg = strerror(errno);
            return false;
        }
        close(fd);
        unlink(test_path.c_str());
        return true;
#endif
    }
}
