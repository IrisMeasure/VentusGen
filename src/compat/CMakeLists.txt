add_library(ventus_compat INTERFACE
        inp_converter.h
        main_inp.h
        compat_utils.h
        support_structs.h
        sub_inp.h
        comments.h
)

target_include_directories(ventus_compat INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
