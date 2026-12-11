//
// CUDA metrics declarations for TurbSim.
// Provides device information and CUDA/NVCC version query functions.

#ifndef VENTUSGEN_METRICS_CUH
#define VENTUSGEN_METRICS_CUH

#include <string>

namespace ventusgen::cuda {
    struct DeviceInfo
    {
        std::string name{};
        int compute_major{};
        int compute_minor{};
        size_t total_global_mem{};
        int multi_processor_count{};
        int max_threads_per_block{};
    };

    std::string get_nvcc_compile_version();
    std::string get_cuda_runtime_version();
    int get_device_count();
    DeviceInfo get_device_info(int device_id);
}

#endif // VENTUSGEN_METRICS_CUH
