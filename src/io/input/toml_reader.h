// Function for parsing .toml file.

#ifndef VENTUSGEN_IO_INPUT_TOML_READER_H
#define VENTUSGEN_IO_INPUT_TOML_READER_H

#include <fmt/format.h>
#include <toml++/toml.hpp>

#include "../../core/aliases.h"
#include "../../result/result.h"

namespace ventusgen {
    inline Result<toml::parse_result> parse_toml(const std::string_view toml_str)
    {
        toml::parse_result parse_result = toml::parse(toml_str);
        if (!parse_result) {
            const auto& error = parse_result.error();
            const auto error_desc = static_cast<std::string>(error.description());
            const int64 line = error.source().begin.line;
            const int64 column = error.source().begin.column;
            const auto source_desc = fmt::format(R"((error occurred at line {}, column {} of the toml file))", line, column);
            return Result<toml::parse_result>::error(fmt::format("{}\n    {}", error_desc, source_desc));
        }
        return Result<toml::parse_result>::success(std::move(parse_result));
    }
}

#endif // VENTUSGEN_IO_INPUT_TOML_READER_H
