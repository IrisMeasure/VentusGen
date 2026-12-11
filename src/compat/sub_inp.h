// Convert the time-series, spectra, or profile files
// (as string) to a .toml format and insert to the main .toml file
// Also convert the table data to a .csv format

#ifndef VENTUSGEN_COMPAT_SUB_INP_H
#define VENTUSGEN_COMPAT_SUB_INP_H

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>
#include <fmt/format.h>

#include "support_structs.h"
#include "compat_utils.h"

#include "../io/input/input_parameters.h"
#include "../core/constants.h"
#include "../core/utils.h"

namespace ventusgen::compat {

    template <typename WriterFn>
    inline TomlCsv convert_user_inp_impl(
        const std::vector<std::string>& lines,
        std::string_view title,
        WriterFn writer_fn,
        std::string_view csv_header = {})
    {
        std::string toml{};
        std::string csv{};
        toml += fmt::format("[\"{}\"]{}", title, newline);

        writer_fn(lines, toml);

        constexpr int64 csv_header_idx = 8;
        if (csv_header.empty()) {
            csv += spaces_to_comma(utils::trim_chars(lines[csv_header_idx]));
        } else {
            csv += std::string(csv_header);
        }
        csv += newline;

        constexpr int64 csv_data_start = csv_header_idx + 3;
        for (int64 i = csv_data_start; i < lines.size(); ++i) {
            std::string line = utils::trim_chars(lines[i]);
            if (!line.empty()) {
                csv += spaces_to_comma(line);
                csv += newline;
            }
        }
        return {.toml = std::move(toml), .csv = std::move(csv)};
    }

    inline TomlCsv convert_user_spec_inp(const std::vector<std::string>& spec_lines)
    {
        return convert_user_inp_impl(spec_lines, UserSpectra::title,
                                   [](const std::vector<std::string>& lines, std::string& toml) {
                                       const UserSpectra user_spec{};
                                       add_scalar_to_toml(user_spec.num_usr_f, lines[3], toml);
                                       add_scalar_to_toml(user_spec.spec_scale1, lines[4], toml);
                                       add_scalar_to_toml(user_spec.spec_scale2, lines[5], toml);
                                       add_scalar_to_toml(user_spec.spec_scale3, lines[6], toml);
                                   },
                                   "Frequency,u_PSD,v_PSD,w_PSD");
    }

    inline TomlCsv convert_user_profile_inp(const std::vector<std::string>& profile_lines)
    {
        return convert_user_inp_impl(profile_lines, UserProfile::title,
                                   [](const std::vector<std::string>& lines, std::string& toml) {
                                       const UserProfile user_profile{};
                                       add_scalar_to_toml(user_profile.num_usr_z, lines[3], toml);
                                       add_scalar_to_toml(user_profile.std_scale1, lines[4], toml);
                                       add_scalar_to_toml(user_profile.std_scale2, lines[5], toml);
                                       add_scalar_to_toml(user_profile.std_scale3, lines[6], toml);
                                   });
    }

}

#endif // VENTUSGEN_COMPAT_SUB_INP_H
