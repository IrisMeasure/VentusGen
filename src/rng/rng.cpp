//
// Random number generator factory: builds the RNG from the resolved run spec.

#include "rng.h"

namespace ventusgen {
    RNG make_rng(const resolver::RngSpec& rng_spec)
    {
        return RNG(rng_spec.rng_type, rng_spec.seed);
    }
}
