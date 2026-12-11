//
// Declares the profile factory function for creating profile objects.

#ifndef VENTUSGEN_PROCESS_PROFILES_PROFILES_H
#define VENTUSGEN_PROCESS_PROFILES_PROFILES_H


#include "base.h"
#include "../common.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::profile {
    Profile* make_profile(const InputParameters& inputs, const UserData& user_data);
}

#endif // VENTUSGEN_PROCESS_PROFILES_PROFILES_H
