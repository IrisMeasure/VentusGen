add_library(ventus_resolver STATIC
        derive_met.cpp
        derive_met.h
        empirical.h
        iec.cpp
        iec.h
        resolve.cpp
        resolve.h
        resolved_case.h
        specs.h
)

target_include_directories(ventus_resolver PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
