// cuFFT error handling utilities for the CUDA module.
// Provides get_cufft_error_string to map cufftResult_t values to readable messages.

#ifndef VENTUSGEN_ERROR_HANDLER_CUH
#define VENTUSGEN_ERROR_HANDLER_CUH

#include <cufft.h>
#include <cuda_runtime_api.h> // CUDART_VERSION: gate cuFFT error codes added in CUDA 13

namespace ventusgen::cuda {
    inline std::string get_cufft_error_string(const cufftResult_t result)
    {
        switch (result) {
        case CUFFT_SUCCESS:
            return "The cuFFT operation was successful";
        case CUFFT_INVALID_PLAN:
            return "cuFFT was passed an invalid plan handle";
        case CUFFT_ALLOC_FAILED:
            return "cuFFT failed to allocate GPU or CPU memory";
        case CUFFT_INVALID_TYPE:
            return "The cuFFT type provided is unsupported";
        case CUFFT_INVALID_VALUE:
            return "User specified an invalid pointer or parameter";
        case CUFFT_INTERNAL_ERROR:
            return "Driver or internal cuFFT library error";
        case CUFFT_EXEC_FAILED:
            return "Failed to execute an FFT on the GPU";
        case CUFFT_SETUP_FAILED:
            return "The cuFFT library failed to initialize";
        case CUFFT_INVALID_SIZE:
            return "User specified an invalid transform size";
        case CUFFT_UNALIGNED_DATA:
            return "Not currently in use";
        case CUFFT_INVALID_DEVICE:
            return "Execution of a plan was on different GPU than plan creation";
        case CUFFT_NO_WORKSPACE:
            return "No workspace has been provided prior to plan execution";
        case CUFFT_NOT_IMPLEMENTED:
            return "Function does not implement functionality for parameters given";
        case CUFFT_NOT_SUPPORTED:
            return "Operation is not supported for parameters given";
#if CUDART_VERSION >= 13000
        // Not present in CUDA 12.x headers (12.9 build fails on them).
        case CUFFT_MISSING_DEPENDENCY:
            return "cuFFT is unable to find a dependency";
        case CUFFT_NVRTC_FAILURE:
            return "An NVRTC failure was encountered during a cuFFT operation";
        case CUFFT_NVJITLINK_FAILURE:
            return "An nvJitLink failure was encountered during a cuFFT operation";
        case CUFFT_NVSHMEM_FAILURE:
            return "An NVSHMEM failure was encountered during a cuFFT operation";
#endif
        }
        return "Unknown cuFFT error";
    }

}

#endif // VENTUSGEN_ERROR_HANDLER_CUH
