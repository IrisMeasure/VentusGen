add_library(ventus_io STATIC
        input/input_parameters.h
        input/user_data.h
        input/parameter_loader.cpp
        input/parameter_loader.h
        input/toml_reader.h
        input/data_reader.h
        input/input.h
        input/input_manager.h

        output/output.h
        output/output_manager.cpp
        output/output_manager.h
        output/output_context.h
        output/turbsim_bts.h
        output/bladed_wnd.h
        output/separate_twr.h
        output/hawc.h
        output/formatted_uvw.h
        output/hub_turb.h
        output/aerodyn_hh.h

        utils/path_handler.cpp
        utils/path_handler.h
        utils/companionship_lock.cpp
        utils/companionship_lock.h
        utils/platform.cpp
        utils/platform.h
)

target_include_directories(ventus_io PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})