// The function for inserting deserialized, strongly-typed TOML objects into `InputParameters`.


#ifndef VENTUSGEN_IO_INPUT_PARAMETER_LOADER_H
#define VENTUSGEN_IO_INPUT_PARAMETER_LOADER_H

#include <toml++/toml.hpp>

#include "input_parameters.h"
#include "../../result/result.h"

namespace ventusgen
{
    Result<InputParameters> load_input_parameters(const toml::parse_result &parsed_toml);
}

#endif // VENTUSGEN_IO_INPUT_PARAMETER_LOADER_H
