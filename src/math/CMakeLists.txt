add_library(ventus_math INTERFACE funcs.h
        integral.h
        interpolation.h)

target_include_directories(ventus_math INTERFACE  ${CMAKE_CURRENT_SOURCE_DIR})
