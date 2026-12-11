// Profile factory implementation for wind profile models.
// Provides make_default_profile and make_profile to construct
// the appropriate Profile object from input parameters.

#include "profiles.h"

#include <magic_enum/magic_enum.hpp>

#include "api.h"
#include "base.h"
#include "iec.h"
#include "log.h"
#include "pl.h"
#include "uniform.h"
#include "usr.h"
#include "../common.h"
#include "../iec_common.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::profile {
    static Profile* make_default_profile(const InputParameters& inputs, const TurbModel turb_model)
    {
        switch (turb_model) {
        case TurbModel::api: { return new ApiProfile(make_api_profile(inputs)); }

        case TurbModel::ieckai:
        case TurbModel::iecvkm:
        case TurbModel::nwtcup:
        case TurbModel::smooth:
        case TurbModel::usrinp:
        case TurbModel::wf_07d:
        case TurbModel::wf_14d:
        case TurbModel::wf_upw:
        case TurbModel::none:

        case TurbModel::mann: { return new PlProfile(make_pl_profile(inputs)); }
        }
        return new PlProfile(make_pl_profile(inputs));
    }

    Profile* make_profile(const InputParameters& inputs, const UserData& user_data)
    {
        const auto& met = inputs.meteorological_boundary_conditions;
        const auto turb_model = get_turb_model(inputs);

        // Apply override
        // todo: (2) API PL_EXP following of IEC wind conditions
        if (turb_model == TurbModel::ieckai && get_iec_wind(inputs).wind_type >= IECWindType::ewm1) {
            return new PlProfile(make_pl_profile(inputs));
        }

        const auto profile_str = utils::as_string(met.wind_profile_type, utils::TextCase::lower);

        if (const auto opt = magic_enum::enum_cast<ProfileModel>(profile_str); opt.has_value()) {
            switch (*opt) {
            case ProfileModel::uniform: {return new UniformProfile(make_uniform_profile(inputs)); }
            case ProfileModel::pl: { return new PlProfile(make_pl_profile(inputs)); }
            case ProfileModel::log: { return new LogProfile(make_log_profile(inputs)); }
            case ProfileModel::iec: { return new IecProfile(make_iec_profile(inputs)); }
            case ProfileModel::api: { return new ApiProfile(make_api_profile(inputs)); }
            case ProfileModel::usr: { return new UsrProfile(make_usr_profile(inputs, user_data)); }
            }
        }
        return make_default_profile(inputs, turb_model);
    }

}
