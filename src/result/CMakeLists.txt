add_library(ventus_result STATIC
        result.cpp
        result.h
)

target_include_directories(ventus_result PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
