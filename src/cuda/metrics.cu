//
// CUDA metrics utilities for querying NVCC compile version, CUDA runtime version, device count, and device properties.

#include "metrics.cuh"

#include <cuda_runtime.h>
#include <sstream>

namespace ventusgen::cuda {
    // 1. Get the compile-time NVCC version (using nvcc predefined macros)
    std::string get_nvcc_compile_version()
    {
        return std::to_string(__CUDACC_VER_MAJOR__) + "." + std::to_string(__CUDACC_VER_MINOR__);
    }

    // 2. Get the runtime driver/runtime version
    std::string get_cuda_runtime_version()
    {
        int version = 0;
        cudaRuntimeGetVersion(&version); // Returns 12000 for 12.0
        return std::to_string(version / 1000) + "." + std::to_string((version % 1000) / 10);
    }

    // 3. Get the number of devices
    int get_device_count()
    {
        int count = 0;
        cudaGetDeviceCount(&count);
        return count;
    }

    // 4. Get detailed information for a specified device
    DeviceInfo get_device_info(int device_id)
    {
        cudaDeviceProp prop{};
        cudaGetDeviceProperties(&prop, device_id);

        return DeviceInfo{
            .name = prop.name,
            .compute_major = prop.major,
            .compute_minor = prop.minor,
            .total_global_mem = prop.totalGlobalMem,
            .multi_processor_count = prop.multiProcessorCount,
            .max_threads_per_block = prop.maxThreadsPerBlock
        };
    }
}
