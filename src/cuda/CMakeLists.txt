find_package(CUDAToolkit REQUIRED)

add_library(ventus_cuda STATIC
        utils.cuh
        metrics.cu
        metrics.cuh
        math_utils.cuh
        error_handler.cuh

        tensor/mann.cuh
        tensor/wind_series.cu
        tensor/wind_series.cuh

        cpsd/fourier_coeffs.cu
        cpsd/fourier_coeffs.cuh
)

set_target_properties(ventus_cuda PROPERTIES
    CUDA_STANDARD 20
    # Quote the value: it is a semicolon-separated list ("75;80;86;89;90;120").
    # Unquoted expansion turns it into extra name/value arguments, which either
    # fails ("incorrect number of arguments") or silently sets bogus properties.
    CUDA_ARCHITECTURES "${VENTUSGEN_CUDA_ARCHITECTURES}"
)

target_link_libraries(ventus_cuda
    PRIVATE
        CUDA::cudart
        CUDA::cublas
        CUDA::cusolver
        CUDA::cufft
)

target_include_directories(ventus_cuda PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
