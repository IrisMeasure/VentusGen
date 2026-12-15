add_library(ventus_app STATIC
        run.h
        run.cpp
)

target_link_libraries(ventus_app
    PRIVATE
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
