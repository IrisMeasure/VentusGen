// Functions for reading user files.

#ifndef VENTUSGEN_IO_INPUT_DATA_READER_H
#define VENTUSGEN_IO_INPUT_DATA_READER_H

#include <fmt/ranges.h>

#include "input_manager.h"
#include "input_parameters.h"
#include "../../dataframe/dataframe.h"

namespace ventusgen::io {
    inline Result<UserData> load_user_data(const InputManager::UserStr& user_str)
    {
        if (!user_str.user_str_loaded) {
            return Result<UserData>::error("Logic error: User files have not been loaded yet.");
        }

        UserData user_data;
        std::vector<std::string> errors;

        if (user_str.model_csv.has_value()) {
            if (auto model_df_res = DataFrame::read_csv_s(user_str.model_csv.value()); model_df_res) {
                user_data.model_df = std::move(model_df_res).unwrap();
            } else {
                errors.push_back(fmt::format("Error reading user model file: {}", model_df_res.message()));
            }
        }

        if (user_str.expr.has_value()) {
            user_data.expr = user_str.expr.value();
        }

        if (user_str.profile_csv.has_value()) {
            if (auto profile_df_res = DataFrame::read_csv_s(user_str.profile_csv.value()); profile_df_res) {
                user_data.profile_df = std::move(profile_df_res).unwrap();
            } else {
                errors.push_back(fmt::format("Error reading user profile file: {}", profile_df_res.message()));
            }
        }

        if (!errors.empty()) {
            return Result<UserData>::error(fmt::format("{}", fmt::join(errors, "\n")));
        }

        return Result<UserData>::success(std::move(user_data));
    }

}

#endif // VENTUSGEN_IO_INPUT_DATA_READER_H
