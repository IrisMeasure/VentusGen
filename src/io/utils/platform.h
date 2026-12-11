// Platform utilities for file locking and path safety checks.
// Provides lock acquisition/release and checks for locked, writable, in-use, and safe paths.

#ifndef VENTUSGEN_IO_UTILS_PLATFORM_H
#define VENTUSGEN_IO_UTILS_PLATFORM_H


#include <string>
#include <filesystem>

namespace platform {
    // companionship_lock
    using native_handle = intptr_t;
    constexpr native_handle invalid_handle = -1;
    native_handle try_acquire_lock(const std::string& lock_path, std::string& err_msg) noexcept;
    void release_lock(native_handle handle) noexcept;
    // path_handler
    bool is_file_locked_by_others(const std::filesystem::path& file, std::string& err_msg) noexcept;
    bool is_directory_writable(const std::filesystem::path& dir, std::string& err_msg) noexcept;
    bool is_target_file_in_use(const std::filesystem::path& file, std::string& err_msg) noexcept;
    bool is_safe_to_operate_on(const std::filesystem::path& file, std::string& err_msg) noexcept;
} // namespace platform


#endif // VENTUSGEN_IO_UTILS_PLATFORM_H
