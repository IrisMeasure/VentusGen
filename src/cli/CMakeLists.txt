add_library(ventus_cli STATIC
        cli_options.h
        cli_options.cpp
)

target_include_directories(ventus_cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ventus_cli PRIVATE ventus_core)
