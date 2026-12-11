add_library(ventus_rng STATIC
        rng.h
        ranlux.h
        xoshiro256pp.h
        rng.cpp
        ziggurat.h
        complex_gaussian_generator.h
)

target_include_directories(ventus_rng PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})