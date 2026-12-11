add_library(ventus_pred INTERFACE
        base.h
        predicate.h
        any_predicate.h
        any_binary_predicate.h
        impl.h
        var_ref.h
)

target_include_directories(ventus_pred INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})