//
// CUDA utility declarations for TurbSim.
// Provides DeviceBuffer for device memory management, make_device_buffer helpers,
// CusolverHandle for cuSOLVER handles, and CudaStream for CUDA stream management.

#ifndef VENTUSGEN_UTILS_CUH
#define VENTUSGEN_UTILS_CUH

#include <type_traits>
#include <ranges> // Ensure this header is included
#include <cuda_runtime.h>
#include <cusolverDn.h>
#include <fmt/format.h>

#include "../result/result.h"

namespace ventusgen::cuda {
    template <typename T>
    class DeviceBuffer
    {
    private:
        T* ptr_ = nullptr;
        int64_t count_ = 0; // Record element count (if T is void, record byte count)
        // Helper function: calculate required bytes and check overflow
        static Result<size_t> calculate_bytes(const int64_t count)
        {
            if (count < 0) { return Result<size_t>::error("negative count"); }
            if constexpr (std::is_void_v<T>) { return Result<size_t>::success(static_cast<size_t>(count)); }
            else {
                if (count == 0) return Result<size_t>::success(0);
                const size_t bytes = static_cast<size_t>(count) * sizeof(T);
                if (bytes / sizeof(T) != static_cast<size_t>(count)) { return Result<size_t>::error("size overflow"); }
                return Result<size_t>::success(bytes);
            }
        }

    public:
        DeviceBuffer() = default;
        ~DeviceBuffer() { free(); }
        // Disable copying
        DeviceBuffer(const DeviceBuffer&) = delete;
        DeviceBuffer& operator=(const DeviceBuffer&) = delete;
        // Move semantics
        DeviceBuffer(DeviceBuffer&& other) noexcept
            : ptr_(other.ptr_), count_(other.count_)
        {
            other.ptr_ = nullptr;
            other.count_ = 0;
        }

        DeviceBuffer& operator=(DeviceBuffer&& other) noexcept
        {
            if (this != &other) {
                free();
                ptr_ = other.ptr_;
                count_ = other.count_;
                other.ptr_ = nullptr;
                other.count_ = 0;
            }
            return *this;
        }

        // Static factory method: allocate device memory
        static Result<DeviceBuffer> alloc(int64_t count)
        {
            auto bytes_res = calculate_bytes(count);
            if (!bytes_res) { return Result<DeviceBuffer>::error(bytes_res.message()); }
            const size_t bytes = bytes_res.unwrap();
            if (bytes == 0) { return Result<DeviceBuffer<T>>::success(DeviceBuffer<T>()); }
            void* raw_ptr = nullptr;
            if (const cudaError_t err = cudaMalloc(&raw_ptr, bytes); err != cudaSuccess) {
                return Result<DeviceBuffer<T>>::error(
                    fmt::format("cudaMalloc failed: {} : {}", cudaGetErrorName(err), cudaGetErrorString(err)));
            }
            DeviceBuffer<T> buf;
            buf.ptr_ = static_cast<T*>(raw_ptr);
            buf.count_ = count;
            return Result<DeviceBuffer<T>>::success(std::move(buf));
        }

        static Result<DeviceBuffer<T>> copy_from_host(std::span<const T> host_data)
            requires (!std::is_void_v<T> && std::is_trivially_copyable_v<T>)
        {
                        const auto count = static_cast<int64_t>(host_data.size());
            // 1. Allocate device memory
            auto alloc_res = alloc(count);
            if (!alloc_res) { return Result<DeviceBuffer<T>>::error(alloc_res.message()); }
            if (count == 0) {
                return alloc_res; // Return directly for empty data
            }
            const DeviceBuffer<T>& buf = alloc_res.unwrap();
                        // 2. Copy data Host -> Device
            const size_t bytes = static_cast<size_t>(count) * sizeof(T);
            if (const cudaError_t err = cudaMemcpy(buf.get(), host_data.data(), bytes, cudaMemcpyHostToDevice); err != cudaSuccess) {
                return Result<DeviceBuffer<T>>::error(
                    fmt::format("cudaMemcpy failed: {} : {}", cudaGetErrorName(err), cudaGetErrorString(err)));
            }
            return alloc_res;
        }

        template <typename Container>
            requires std::ranges::contiguous_range<Container>
            && std::is_trivially_copyable_v<std::ranges::range_value_t<Container>>
        Status copy_from_host(const Container& container)
        {
            // At compile time, automatically match the concrete or void span overload above based on current T
            return copy_from_host(std::span<const std::ranges::range_value_t<Container>>(
                container.data(), container.size()));
        }

        void free() noexcept
        {
            if (ptr_) {
                cudaFree(ptr_);
                ptr_ = nullptr;
                count_ = 0;
            }
        }

        T* get() const noexcept { return ptr_; }
        [[nodiscard]] int64_t size() const noexcept { return count_; }

        [[nodiscard]] int64_t bytes() const noexcept
        {
            if constexpr (std::is_void_v<T>) { return count_; }
            else { return count_ * sizeof(T); }
        }

        T* release() noexcept
        {
            T* tmp = ptr_;
            ptr_ = nullptr;
            count_ = 0;
            return tmp;
        }
    };

    // Generic deduction helper function
    template <typename Container>
        requires std::ranges::contiguous_range<Container>
        && std::is_trivially_copyable_v<std::ranges::range_value_t<Container>>
    Result<DeviceBuffer<std::ranges::range_value_t<Container>>>
    make_device_buffer(const Container& container)
    {
        // Extract the container's value type (e.g., vector<double> -> double)
        using T = std::ranges::range_value_t<Container>;

        // Manually construct span to bridge container and internal interface
        std::span<const T> host_span(container.data(), container.size());

        // Call the static method inside the class
        return DeviceBuffer<T>::copy_from_host(host_span);
    }

    template <typename T>
    Result<DeviceBuffer<T>> make_device_buffer(int64_t count)
    {
        // Directly forward to the static alloc method inside the class
        return DeviceBuffer<T>::alloc(count);
    }


    class CusolverHandle
    {
    private:
        cusolverDnHandle_t handle_ = nullptr;
        // Private constructor, can only be created through static factory method
        explicit CusolverHandle(cusolverDnHandle_t h) noexcept : handle_(h) {}

    public:
        // 1. Default constructor (empty handle)
        CusolverHandle() = default;
        // 2. Destructor: automatically release resources
        ~CusolverHandle() noexcept
        {
            if (handle_) {
                cusolverDnDestroy(handle_);
                handle_ = nullptr;
            }
        }

        // 3. Disable copy semantics (prevent double free)
        CusolverHandle(const CusolverHandle&) = delete;
        CusolverHandle& operator=(const CusolverHandle&) = delete;
        // 4. Enable move semantics (support returning from factory method)
        CusolverHandle(CusolverHandle&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }

        CusolverHandle& operator=(CusolverHandle&& other) noexcept
        {
            if (this != &other) {
                // Release resources currently held by this object
                if (handle_) { cusolverDnDestroy(handle_); }
                // Take over the other object's resources
                handle_ = other.handle_;
                other.handle_ = nullptr;
            }
            return *this;
        }

        // 5. Get underlying handle (for passing to native CUDA API)
        [[nodiscard]] cusolverDnHandle_t get() const noexcept { return handle_; }
        // 6. Implicit conversion operator (optional, convenient for passing directly to cuSOLVER API)
        operator cusolverDnHandle_t() const noexcept { return handle_; }
        // 7. Convenience method: set current stream
        cusolverStatus_t setStream(cudaStream_t stream) const noexcept { return cusolverDnSetStream(handle_, stream); }
        // 8. Static factory method: safely create and return Result
        static Result<CusolverHandle> create()
        {
            cusolverDnHandle_t h = nullptr;
            if (const cusolverStatus_t status = cusolverDnCreate(&h); status != CUSOLVER_STATUS_SUCCESS) {
                return Result<CusolverHandle>::error(
                    fmt::format("cusolverDnCreate failed with error code {}", static_cast<int>(status))
                );
            }
            return Result<CusolverHandle>::success(CusolverHandle(h));
        }
    };

    class CudaStream
    {
    private:
        cudaStream_t stream_ = nullptr;

        explicit CudaStream(cudaStream_t s) noexcept : stream_(s) {}

    public:
        CudaStream() = default;
        ~CudaStream() noexcept { if (stream_) { cudaStreamDestroy(stream_); } }

        CudaStream(const CudaStream&) = delete;
        CudaStream& operator=(const CudaStream&) = delete;

        CudaStream(CudaStream&& other) noexcept : stream_(other.stream_) { other.stream_ = nullptr; }

        CudaStream& operator=(CudaStream&& other) noexcept
        {
            if (this != &other) {
                if (stream_) cudaStreamDestroy(stream_);
                stream_ = other.stream_;
                other.stream_ = nullptr;
            }
            return *this;
        }

        [[nodiscard]] cudaStream_t get() const noexcept { return stream_; }
        operator cudaStream_t() const noexcept { return stream_; }

        [[nodiscard]] cudaError_t synchronize() const noexcept { return cudaStreamSynchronize(stream_); }

        static Result<CudaStream> create(unsigned int flags = 0)
        {
            cudaStream_t s = nullptr;
            if (const cudaError_t err = cudaStreamCreateWithFlags(&s, flags); err != cudaSuccess) {
                return Result<CudaStream>::error(
                    fmt::format("cudaStreamCreateWithFlags failed: {}", cudaGetErrorString(err))
                );
            }
            return Result<CudaStream>::success(CudaStream(s));
        }
    };
}


#endif // VENTUSGEN_UTILS_CUH
