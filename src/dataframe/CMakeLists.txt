add_library(ventus_dataframe STATIC
        dataframe.h
        dataframe.cpp
        dataframe_stats.cpp
)

target_include_directories(ventus_dataframe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})