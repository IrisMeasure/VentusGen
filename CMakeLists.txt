cmake_minimum_required(VERSION 3.25)
project(VentusGen VERSION 0.2.0 LANGUAGES C CXX)

# Single source of truth for the version string shown by the binary and written into output file headers.
add_compile_definitions(VENTUSGEN_VERSION="${PROJECT_VERSION}")

# Build configuration reported by `VentusGen --version` (empty when the
# generator is multi-config and no build type was selected).
add_compile_definitions(VENTUSGEN_BUILD_TYPE="${CMAKE_BUILD_TYPE}")

# Release artifacts are 64-bit only.  A 32-bit developer shell (such as the
# default "Developer Command Prompt" on Windows) silently produces an x86
# binary, so fail at configure time instead of shipping one.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "VentusGen requires a 64-bit toolchain (CMAKE_SIZEOF_VOID_P=${CMAKE_SIZEOF_VOID_P}). "
        "On Windows, open an 'x64 Native Tools' shell (vcvars64) or run the win-msvc "
        "preset from one.")
endif()

option(ENABLE_CUDA "Enable CUDA support" OFF)

# Release builds are single precision only, and the CUDA backend is single precision
# throughout (cuSOLVER Cholesky, cuFFT and the Philox generators), so the two
# options are mutually exclusive.  Fail here, before any CUDA compiler
# detection, instead of failing deep inside src/cuda with a type mismatch.
option(USE_DOUBLE "Use double precision for all calculations (CPU builds only)" OFF)
if(USE_DOUBLE AND ENABLE_CUDA)
    message(FATAL_ERROR
        "USE_DOUBLE=ON is not compatible with ENABLE_CUDA=ON: the CUDA backend is "
        "single precision only in this release.  Build double precision with the CPU "
        "backend instead: -DENABLE_CUDA=OFF (or use the win-msvc-double preset).")
endif()
if(USE_DOUBLE)
    add_compile_definitions(USE_DOUBLE)
endif()

# CUDA architecture list.  "native" compiles for the local GPU (handy for
# development); release builds should pass an explicit list, e.g.
#   -DVENTUSGEN_CUDA_ARCHITECTURES=75;80;86;89;90;120
set(VENTUSGEN_CUDA_ARCHITECTURES "native" CACHE STRING
    "CUDA architectures to compile for (native, or a list such as 75;80;86;89;90;120)")
if(ENABLE_CUDA)
    include(CheckLanguage)
    check_language(CUDA)
    if(CMAKE_CUDA_COMPILER)
        enable_language(CUDA)
        message(STATUS "CUDA compiler found, enabling CUDA support.")
        set(CMAKE_CUDA_STANDARD 20)
        set(CMAKE_CUDA_STANDARD_REQUIRED ON)
        # Reported by `VentusGen --version` (CUDA builds only).  Uses the toolkit
        # version that nvcc belongs to, not the driver's maximum runtime version.
        add_compile_definitions(VENTUSGEN_CUDA_VERSION="${CMAKE_CUDA_COMPILER_VERSION}")
    else()
        message(STATUS "CUDA compiler not found. Building without CUDA.")
        set(ENABLE_CUDA OFF CACHE BOOL "Enable CUDA support" FORCE)
    endif()
endif()

# Basic Configuration and Output Directory
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Global Compiler Options (AVX Instruction Set & Disable Exceptions)
option(ENABLE_AVX512 "Enable AVX-512 instructions for extreme performance" OFF)
function(add_cxx_compile_options)
    foreach(opt ${ARGN})
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:${opt}>)
    endforeach()
endfunction()
if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    add_cxx_compile_options(/utf-8 /Zc:__cplusplus /permissive-)
    if (ENABLE_AVX512)
        message(STATUS "MSVC: Enabling AVX-512 instructions.")
        add_cxx_compile_options(/arch:AVX512)
    else ()
        message(STATUS "MSVC: Enabling AVX2 instructions (default).")
        add_cxx_compile_options(/arch:AVX2)
    endif ()
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"))
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "(x86|x64|x86_64|amd64|AMD64)")
        if (ENABLE_AVX512)
            message(STATUS "GCC/Clang: Enabling AVX-512 instructions.")
            add_cxx_compile_options(-mavx512f -mavx512dq -mavx512bw -mavx512vl -mfma -fno-math-errno -fno-rounding-math -fcx-limited-range)
        else ()
            message(STATUS "GCC/Clang: Enabling AVX2 instructions (default).")
            add_cxx_compile_options(-mavx2 -mfma -fno-math-errno -fno-rounding-math -fcx-limited-range)
        endif ()
        # todo: Remove nan and inf in the program
#        add_cxx_compile_options(-funsafe-math-optimizations)
    endif ()
elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    add_cxx_compile_options(/utf-8 /Zc:__cplusplus /permissive-)
    add_cxx_compile_options(/clang:-fno-math-errno /clang:-fno-rounding-math /clang:-fcx-limited-range)
#    add_cxx_compile_options(/clang:-funsafe-math-optimizations)
    if (ENABLE_AVX512)
        message(STATUS "clang-cl: Enabling AVX-512 instructions.")
        add_cxx_compile_options(/clang:-mavx512f /clang:-mavx512dq /clang:-mavx512bw /clang:-mavx512vl /clang:-mfma)
    else ()
        message(STATUS "clang-cl: Enabling AVX2 instructions (default).")
        add_cxx_compile_options(/clang:-mavx2 /clang:-mfma)
    endif ()
endif ()

# Force static linking of the C/C++ runtime library (/MT instead of /MD)
if(MSVC OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"))
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Reproducible binaries: replace the PE time stamp (and the copy of it in the
# debug directory) with a content hash, so building the same source twice yields
# byte-identical executables.  Supported by link.exe and by clang-cl/lld-link.
if(MSVC OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"))
    add_link_options(/Brepro)
endif()

# Path-independent binaries: third-party headers (fmt's assertions, for example)
# expand __FILE__ to the absolute path they were compiled from, which would make
# the executable depend on the build directory.  Trim that prefix at compile time.
# /PDBALTPATH stores only the PDB file name instead of its absolute path.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}" _vg_src_root_native)
    add_cxx_compile_options("/d1trimfile:${_vg_src_root_native}\\")
    add_link_options("/PDBALTPATH:%_PDB%")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    add_cxx_compile_options("/clang:-ffile-prefix-map=${CMAKE_SOURCE_DIR}/="
                            "/clang:-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=")
endif()

# Disable exceptions (global, applies to C++ only)
if (MSVC)
    string(REGEX REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif ()
if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"))
    message(STATUS "Disabling exceptions for MSVC / clang-cl")
    add_cxx_compile_options(/EHs-c-)
    add_compile_definitions(_HAS_EXCEPTIONS=0)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(STATUS "Disabling exceptions for GCC / native Clang")
    add_cxx_compile_options(-fno-exceptions)
endif ()

# LTO / IPO Global Configuration
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error LANGUAGES CXX)
if (ipo_supported)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
    message(STATUS "LTO enabled: Standard IPO")
else ()
    message(WARNING "IPO/LTO is not supported: ${ipo_error}")
endif ()

# Options that select which third-party code is compiled in.
option(ENABLE_UEXPR "Enable ExprTK support for user-defined expressions" OFF)

# Third-party dependencies: header-only, fetched at configure time (or taken
# from a local checkout, see cmake/Dependencies.cmake).  The single interface
# target carries all include roots and compile definitions.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Dependencies.cmake)
link_libraries(ventusgen_deps)

if(ENABLE_CUDA)
    add_compile_definitions(FMT_UNICODE=0)
    add_compile_definitions(EIGEN_NO_CUDA)
    add_compile_definitions(EIGEN_DONT_VECTORIZE)
    add_compile_definitions(ENABLE_CUDA)
endif()

# Find and Globally Link BLAS Backend
if (NOT DEFINED BLAS)
    if (APPLE)
        set(BLAS "ACCELERATE" CACHE STRING "Choose the BLAS library to use")
    else ()
        set(BLAS "NONE" CACHE STRING "Choose the BLAS library to use")
    endif ()
endif ()

set_property(CACHE BLAS PROPERTY STRINGS "NONE" "OPENBLAS" "MKL" "ACCELERATE")
string(TOUPPER "${BLAS}" BLAS_UPPER)

# The backend that is actually linked (reported by `VentusGen --version`); stays
# NONE when the requested package is missing and Eigen's fallback is used.
set(VENTUSGEN_BLAS_BACKEND "NONE")

if (BLAS_UPPER STREQUAL "MKL")
    set(MKL_LINK static)
    set(MKL_THREADING sequential)
    find_package(MKL CONFIG QUIET)
    if (MKL_FOUND)
        link_libraries(MKL::MKL)
        add_compile_definitions(EIGEN_USE_BLAS EIGEN_USE_LAPACKE EIGEN_USE_MKL_ALL)
        message(STATUS "BLAS Backend: Intel MKL")
        set(VENTUSGEN_BLAS_BACKEND "MKL")
    else ()
        message(WARNING "Intel MKL not found. Falling back to Eigen's header-only implementation.")
    endif ()
endif ()

if (BLAS_UPPER STREQUAL "OPENBLAS")
    find_package(lapack CONFIG QUIET)
    find_package(OpenBLAS CONFIG QUIET)
    if (lapack_FOUND AND OpenBLAS_FOUND)
        link_libraries(lapack OpenBLAS::OpenBLAS)
        add_compile_definitions(EIGEN_USE_BLAS EIGEN_USE_LAPACK EIGEN_FORCE_OPENBLAS_SINGLE_THREAD OPENBLAS_STATIC)
        message(STATUS "BLAS Backend: OpenBLAS")
        set(VENTUSGEN_BLAS_BACKEND "OPENBLAS")
    else ()
        message(WARNING "OPENBLAS not found. Falling back to Eigen's header-only implementation.")
    endif ()
endif ()

if (BLAS_UPPER STREQUAL "ACCELERATE")
    find_library(ACCELERATE_FRAMEWORK Accelerate)
    if (ACCELERATE_FRAMEWORK)
        link_libraries(${ACCELERATE_FRAMEWORK})
        add_compile_definitions(EIGEN_USE_BLAS EIGEN_USE_LAPACK EIGEN_USE_ACCELERATE)
        message(STATUS "BLAS Backend: Apple Accelerate")
        set(VENTUSGEN_BLAS_BACKEND "ACCELERATE")
    else ()
        message(WARNING "Accelerate framework not found. Falling back to Eigen's header-only implementation.")
    endif ()
endif ()

# LLVM/Clang on macOS needs to explicitly link the C++ standard library
if (APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    link_libraries(c++)
endif()

# Reported by `VentusGen --version`; "NONE" means Eigen's header-only implementation.
add_compile_definitions(VENTUSGEN_BLAS="${VENTUSGEN_BLAS_BACKEND}")

# Add subdirectories
add_subdirectory(src/core)
add_subdirectory(src/resolver)
add_subdirectory(src/math)
add_subdirectory(src/dataframe)
add_subdirectory(src/predicate)
add_subdirectory(src/io)
add_subdirectory(src/validation)
add_subdirectory(src/rng)
add_subdirectory(src/process)
add_subdirectory(src/compat)
add_subdirectory(src/result)
add_subdirectory(src/cli)
add_subdirectory(src/app)

if(ENABLE_CUDA)
    add_subdirectory(src/cuda)
endif()

add_executable(${PROJECT_NAME} src/main.cpp)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        ventus_app
        ventus_cli
        ventus_core
        ventus_validation
        ventus_io
        ventus_process
        ventus_compat
        ventus_dataframe
        ventus_pred
        ventus_rng
        ventus_result
)

if(ENABLE_CUDA)
    target_link_libraries(${PROJECT_NAME} PRIVATE ventus_cuda)
endif()

# ---------------------------------------------------------------------------
# Install rules (release packaging): cmake --install <build> --prefix <dir>
#
# Layout:
#   bin/                      VentusGen executable
#   share/doc/ventusgen/      LICENSE, NOTICE, third-party notices, dependencies
#   share/doc/ventusgen/LICENSES/   full third-party license texts
#   share/ventusgen/examples/       example inputs (examples/)
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
set(VENTUSGEN_DOC_DIR "${CMAKE_INSTALL_DATADIR}/doc/ventusgen")
set(VENTUSGEN_EXAMPLE_DIR "${CMAKE_INSTALL_DATADIR}/ventusgen/examples")

install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
            "${CMAKE_CURRENT_SOURCE_DIR}/NOTICE"
            "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
            "${CMAKE_CURRENT_SOURCE_DIR}/DEPENDENCIES.md"
        DESTINATION "${VENTUSGEN_DOC_DIR}")

# Written during the documentation phase; do not fail before they exist.
install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
            "${CMAKE_CURRENT_SOURCE_DIR}/CHANGELOG.md"
        DESTINATION "${VENTUSGEN_DOC_DIR}"
        OPTIONAL)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/LICENSES/"
        DESTINATION "${VENTUSGEN_DOC_DIR}/LICENSES")

# Examples are listed explicitly: install(DIRECTORY) would also copy untracked
# scratch files that happen to sit in examples/ (e.g. locally generated output
# files), which makes the installed tree differ from an export of the tracked sources.
install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/README.md"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/VentusGen.toml"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/legacy_ieckai.inp"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/legacy_ieckai.toml"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/mann.toml"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/profile.csv"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/spectrum.csv"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/TurbSim.inp"
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/usrinp.toml"
        DESTINATION "${VENTUSGEN_EXAMPLE_DIR}")
