// Profile factory implementation for wind profile models.
// Builds the profile selected by the resolved input spec; it does not read the
// input tables any more (the model selection and the reference state live in the
// resolver).

#include "profiles.h"

#include <memory>

#include "api.h"
#include "base.h"
#include "iec.h"
#include "log.h"
#include "pl.h"
#include "uniform.h"
#include "usr.h"

namespace ventusgen::profile {
    std::unique_ptr<Profile> make_profile(const resolver::ProfileSpec& spec,
                                          const resolver::GridSpec::Space& space,
                                          const UserData& user_data)
    {
        switch (spec.model) {
        case ProfileModel::uniform:
            return std::make_unique<UniformProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang);
        case ProfileModel::pl:
            return std::make_unique<PlProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang, spec.pl_exp);
        case ProfileModel::log:
            return std::make_unique<LogProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang, spec.z0,
                                                spec.psi_m);
        case ProfileModel::iec:
            // The IEC profile's rotor geometry comes from the resolved grid, so
            // it stays the same geometry the time series grid uses.
            return std::make_unique<IecProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang,
                                                spec.pl_exp, spec.z0, space.z_hub, space.rotor_diameter);
        case ProfileModel::api:
            return std::make_unique<ApiProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang);
        case ProfileModel::usr:
            return std::make_unique<UsrProfile>(make_usr_profile(spec, user_data));
        }
        // Unreachable for a spec produced by resolve_profile(); keep a defined
        // fallback in case of an out-of-range enum value.
        return std::make_unique<PlProfile>(spec.ref_ht, spec.u_ref, spec.h_ang, spec.v_ang, spec.pl_exp);
    }
}
