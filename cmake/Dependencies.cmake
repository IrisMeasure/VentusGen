# Third-party dependencies for VentusGen.

include(FetchContent)

set(VENTUSGEN_BUNDLED_DEPS "AUTO" CACHE STRING
    "Use the third_party/ copies when present (AUTO=fetch if missing, ON=require, OFF=always fetch)")
set_property(CACHE VENTUSGEN_BUNDLED_DEPS PROPERTY STRINGS AUTO ON OFF)

set(_ventusgen_third_party "${CMAKE_CURRENT_LIST_DIR}/../third_party")

# _ventusgen_use_bundled(<label> <relative path> <out var>)
function(_ventusgen_use_bundled label rel_path out_var)
    if(VENTUSGEN_BUNDLED_DEPS STREQUAL "OFF")
        set(${out_var} FALSE PARENT_SCOPE)
        return()
    endif()
    if(EXISTS "${_ventusgen_third_party}/${rel_path}")
        message(STATUS "VentusGen: using bundled ${label} (third_party/${rel_path})")
        set(${out_var} TRUE PARENT_SCOPE)
    else()
        if(VENTUSGEN_BUNDLED_DEPS STREQUAL "ON")
            message(FATAL_ERROR
                "VENTUSGEN_BUNDLED_DEPS=ON but third_party/${rel_path} does not exist.")
        endif()
        set(${out_var} FALSE PARENT_SCOPE)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Eigen -> <Eigen/Core>; bundled root is third_party/eigen3, fetched root is <repo>
# ---------------------------------------------------------------------------
_ventusgen_use_bundled(Eigen eigen3 _vg_eigen_bundled)
if(_vg_eigen_bundled)
    set(_vg_eigen_include "${_ventusgen_third_party}/eigen3")
else()
    FetchContent_Declare(eigen
        GIT_REPOSITORY https://gitlab.com/libeigen/eigen
        GIT_TAG        5.0.1
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  cmake-do-not-use     # never add_subdirectory() upstream CMake
    )
    FetchContent_MakeAvailable(eigen)
    set(_vg_eigen_include "${eigen_SOURCE_DIR}")
endif()

# ---------------------------------------------------------------------------
# toml++ -> <toml++/toml.hpp>; bundled root is third_party, fetched root is <repo>/include
# ---------------------------------------------------------------------------
_ventusgen_use_bundled(toml++ toml++ _vg_toml_bundled)
if(_vg_toml_bundled)
    set(_vg_toml_include "${_ventusgen_third_party}")
else()
    FetchContent_Declare(tomlplusplus
        GIT_REPOSITORY https://github.com/marzer/tomlplusplus
        GIT_TAG        v3.4.0
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  cmake-do-not-use
    )
    FetchContent_MakeAvailable(tomlplusplus)
    set(_vg_toml_include "${tomlplusplus_SOURCE_DIR}/include")
endif()

# ---------------------------------------------------------------------------
# {fmt} -> <fmt/format.h>; bundled root is third_party, fetched root is <repo>/include
# ---------------------------------------------------------------------------
_ventusgen_use_bundled(fmt fmt _vg_fmt_bundled)
if(_vg_fmt_bundled)
    set(_vg_fmt_include "${_ventusgen_third_party}")
else()
    FetchContent_Declare(fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt
        GIT_TAG        12.2.0
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  cmake-do-not-use
    )
    FetchContent_MakeAvailable(fmt)
    set(_vg_fmt_include "${fmt_SOURCE_DIR}/include")
endif()

# ---------------------------------------------------------------------------
# magic_enum -> <magic_enum/magic_enum.hpp>; bundled root is third_party -> <repo>/include
# ---------------------------------------------------------------------------
_ventusgen_use_bundled(magic_enum magic_enum _vg_magic_bundled)
if(_vg_magic_bundled)
    set(_vg_magic_include "${_ventusgen_third_party}")
else()
    FetchContent_Declare(magic_enum
        GIT_REPOSITORY https://github.com/Neargye/magic_enum
        GIT_TAG        v0.9.8
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  cmake-do-not-use
    )
    FetchContent_MakeAvailable(magic_enum)
    set(_vg_magic_include "${magic_enum_SOURCE_DIR}/include")
endif()

# ---------------------------------------------------------------------------
# ExprTk (optional; single header at repository root)
# ---------------------------------------------------------------------------
if(ENABLE_UEXPR)
    if(EXISTS "${_ventusgen_third_party}/exprtk.hpp")
        message(STATUS "VentusGen: using bundled ExprTk (third_party/exprtk.hpp)")
        set(_vg_exprtk_include "${_ventusgen_third_party}")
    else()
        if(NOT VENTUSGEN_EXPRTK_TAG)
            message(FATAL_ERROR
                "ENABLE_UEXPR=ON requires an ExprTk revision: configure with "
                "-DVENTUSGEN_EXPRTK_TAG=<commit-sha-or-tag>, or place exprtk.hpp in third_party/.")
        endif()
        FetchContent_Declare(exprtk
            GIT_REPOSITORY https://github.com/ArashPartow/exprtk
            GIT_TAG        ${VENTUSGEN_EXPRTK_TAG}
            SOURCE_SUBDIR  cmake-do-not-use
        )
        FetchContent_MakeAvailable(exprtk)
        set(_vg_exprtk_include "${exprtk_SOURCE_DIR}")
    endif()
endif()

# ---------------------------------------------------------------------------
# Aggregate usage requirements
# ---------------------------------------------------------------------------
add_library(ventusgen_deps INTERFACE)

target_include_directories(ventusgen_deps INTERFACE
    ${_vg_eigen_include}
    ${_vg_toml_include}
    ${_vg_fmt_include}
    ${_vg_magic_include}
    ${_ventusgen_third_party}     # <pocketfft_hdronly.h> (always vendored)
)

if(ENABLE_UEXPR)
    target_include_directories(ventusgen_deps INTERFACE ${_vg_exprtk_include})
    target_compile_definitions(ventusgen_deps INTERFACE USE_EXPR)
endif()

target_compile_definitions(ventusgen_deps INTERFACE
    FMT_HEADER_ONLY=1
    TOML_HEADER_ONLY=1
    TOML_SHARED_LIB=0
    TOML_EXCEPTIONS=0
    POCKETFFT_NO_EXCEPTIONS
)
