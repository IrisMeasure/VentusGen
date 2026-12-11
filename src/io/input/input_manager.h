// The `InputManager` supports both the native TOML format and the legacy
// .inp format (transparently converted to TOML via the compat layer,
// with converted artifacts optionally written back to disk). It also
// lazily reads user-specified external files referenced by the input
// parameters, resolving relative paths against the input file's
// directory and aggregating any read failures into a status report.

#ifndef VENTUSGEN_IO_INPUT_INPUT_MANAGER_H
#define VENTUSGEN_IO_INPUT_INPUT_MANAGER_H

#include <filesystem>
#include <fstream>

#include <fmt/format.h>

#include "input_parameters.h"
#include "../../compat/inp_converter.h"
#include "../../result/result.h"
#include "../../core/utils.h"

namespace ventusgen::io {
    struct InputManager
    {
        std::filesystem::path abs_input_path{};
        bool is_toml_input {};
        std::string toml {};

        struct UserStr{
            bool user_str_loaded = false;
            std::optional<std::string> model_csv {};
            std::optional<std::string> profile_csv {};
            std::optional<std::string> expr {};
        } user_str {};

        std::optional<std::filesystem::path> model_csv_path {};
        std::optional<std::filesystem::path> profile_csv_path {};

        StatusAggregator user_file_reporter {};

        // std::filesystem::path echo_path{};

    private:
        explicit InputManager(std::filesystem::path abs_input_path, std::string toml,
            std::optional<std::string> model_csv = std::nullopt,
            std::optional<std::string> profile_csv = std::nullopt,
            std::optional<std::filesystem::path> model_csv_path = std::nullopt,
            std::optional<std::filesystem::path> profile_csv_path = std::nullopt,
            const bool is_toml_input = true) :
            abs_input_path(std::move(abs_input_path)),
            is_toml_input(is_toml_input),
            toml(std::move(toml)),
            user_str({.user_str_loaded = !is_toml_input, .model_csv = std::move(model_csv), .profile_csv = std::move(profile_csv),}),
            model_csv_path(std::move(model_csv_path)),
            profile_csv_path(std::move(profile_csv_path))
            // echo_path(std::filesystem::path(abs_input_path).replace_extension(".ech"))
        {}

    public:
        static Result<InputManager> init(const std::filesystem::path& input_path)
        {
            std::error_code ec;
            auto abs_input_path = std::filesystem::canonical(input_path, ec);

            if (ec) {
                return Result<InputManager>::error(
                    fmt::format("Input file does not exist: {}", input_path.string()));
            }

            auto input_str_res = utils::read_text(input_path);
            if (!input_str_res) {
                return Result<InputManager>::error(input_str_res.message());
            }
            auto input_str = std::move(input_str_res).unwrap();

            if (input_path.extension() == ".toml") {
                return Result<InputManager>::success(InputManager(abs_input_path, std::move(input_str)));
            }

            auto converted_res = compat::convert_inp(input_str, abs_input_path);
            if (!converted_res) {
                return Result<InputManager>::error(converted_res.message());
            }
            auto [toml, model_csv, profile_csv, model_csv_path, profile_csv_path] = std::move(converted_res).unwrap();

            return Result<InputManager>::success(InputManager(std::move(abs_input_path), std::move(toml),
                std::move(model_csv), std::move(profile_csv), std::move(model_csv_path), std::move(profile_csv_path), false));
        }

        // todo: Error may occur during writing
        void write_converted_toml() const
        {
            if (!is_toml_input) {
                const auto converted_toml_path = std::filesystem::path(abs_input_path).replace_extension(".toml");
                std::ofstream out_file(converted_toml_path);
                out_file << toml;
                out_file.flush();
            }
        }

        void write_converted_csv() const
        {
            if (model_csv_path.has_value()) {
                std::ofstream out_file(model_csv_path.value());
                out_file << user_str.model_csv.value();
                out_file.flush();
            }
            if (profile_csv_path.has_value()) {
                std::ofstream out_file(profile_csv_path.value());
                out_file << user_str.profile_csv.value();
                out_file.flush();
            }
        }

        void read_user_files(const InputParameters& inputs)
        {

            if (user_str.user_str_loaded) {
                return;
            }

            auto resolve = [this](const std::string& path_str) -> std::filesystem::path {
                std::filesystem::path p(path_str);
                return p.is_absolute() ? p : abs_input_path.parent_path() / p;
            };

            const auto &met = inputs.meteorological_boundary_conditions;

            const auto turb_model = utils::as_string(met.turb_model, utils::TextCase::upper);
            const auto model_csv_mask = turb_model == "USRINP";
            const auto expr_mask = turb_model == "UEXPR" || turb_model == "HDEXPR";

            if (model_csv_mask || expr_mask) {
                const auto model_file_path = resolve(utils::as_string(met.user_file));
                auto text_res = utils::read_text(model_file_path);
                user_file_reporter += text_res.status();
                if (text_res) {
                    if (model_csv_mask) {
                        user_str.model_csv = std::move(text_res).unwrap();
                    } else {
                        user_str.expr = std::move(text_res).unwrap();
                    }
                }
            }

            const auto profile = utils::as_string(met.wind_profile_type, utils::TextCase::upper);
            if (profile == "USR") {
                const auto profile_file_path = resolve(utils::as_string(met.profile_file));
                auto text_res = utils::read_text(profile_file_path);
                user_file_reporter += text_res.status();
                if (text_res) {
                    user_str.profile_csv = std::move(text_res).unwrap();
                }
            }

            user_str.user_str_loaded = true;
        }

    };
}

#endif // VENTUSGEN_IO_INPUT_INPUT_MANAGER_H
