// Various support structs for convertion

#ifndef VENTUSGEN_COMPAT_SUPPORT_STRUCTS_H
#define VENTUSGEN_COMPAT_SUPPORT_STRUCTS_H

#include <filesystem>
#include <string>
#include <optional>

namespace ventusgen::compat {
    struct ValueComment
    {
        std::string value{};
        std::string comment{};
    };

    struct TomlCsv
    {
        std::string toml;
        std::string csv;
    };

    struct ConvertedInp
    {
        std::string toml{};
        std::optional<std::string> model_csv{};
        std::optional<std::string> profile_csv{};
        std::optional<std::filesystem::path> model_csv_path{};
        std::optional<std::filesystem::path> profile_csv_path{};
    };
}

#endif // VENTUSGEN_COMPAT_SUPPORT_STRUCTS_H
