//
// Declares the profile factory function for creating profile objects.

#ifndef VENTUSGEN_PROCESS_PROFILES_PROFILES_H
#define VENTUSGEN_PROCESS_PROFILES_PROFILES_H

#include <memory>

#include "base.h"
#include "../../io/input/user_data.h"
#include "../../resolver/specs.h"

namespace ventusgen::profile {
    // Constructs the profile selected by the resolved spec.  The geometry comes
    // from the resolved grid (the IEC profile needs the hub height and the rotor
    // diameter); the only remaining input data is the loaded user table.  The
    // returned object is owned by the caller for the whole run.
    std::unique_ptr<Profile> make_profile(const resolver::ProfileSpec& spec,
                                          const resolver::GridSpec::Space& space,
                                          const UserData& user_data);
}

#endif // VENTUSGEN_PROCESS_PROFILES_PROFILES_H
