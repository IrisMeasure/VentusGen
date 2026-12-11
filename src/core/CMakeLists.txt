add_library(ventus_core STATIC
        aliases.h
        utils.h
        enums.h
        constants.h
        concepts.h
        app_metrics.cpp
        app_metrics.h
        runtime_context.h
)

target_include_directories(ventus_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
