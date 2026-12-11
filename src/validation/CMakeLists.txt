add_library(ventus_validation STATIC
        base.cpp
        base.h
        main_inputs.cpp
        main_inputs.h
        user_data.cpp
        user_data.h
        validation.h
        validate_ventus.cpp
        validate_ventus.h

        turb_models/ieckai.cpp
        turb_models/base.h
        turb_models/iecvkm.cpp
        turb_models/turb_models.h
        turb_models/user_spec.cpp
        turb_models/nwtcup.cpp
        turb_models/none.cpp
        turb_models/api.cpp
        turb_models/nwtc_common.cpp
        turb_models/mann.cpp
)

target_include_directories(ventus_validation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})