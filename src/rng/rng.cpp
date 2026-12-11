//
// Random number generator factory for TurbSim.
// Provides make_rng to construct an RNG from runtime input parameters.

#include "rng.h"

#include <magic_enum/magic_enum.hpp>

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../core/utils.h"
#include "../io/input/input_parameters.h"
#include "../math/funcs.h"

namespace ventusgen {
        RNG make_rng(const InputParameters& inputs)
    {
        const auto& ro = inputs.runtime_options;
        const int64 rand_seed = utils::as_int(ro.rand_seed);
        const auto seed = static_cast<std::uint64_t>(rand_seed);
        const auto rng_str = utils::as_string(ro.prng, utils::TextCase::lower);
        const auto rng_enum = *magic_enum::enum_cast<RngType>(rng_str);
        return RNG(rng_enum, seed);
    }
}
