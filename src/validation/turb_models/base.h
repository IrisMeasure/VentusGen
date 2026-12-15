//
// Validation helpers for turbulence model inputs and inline validators for wind profile, reference velocity, reference height, latitude, ustar, zi, pc, z0, and related warnings.

#ifndef VENTUSGEN_VALIDATION_TURB_MODELS_BASE_H
#define VENTUSGEN_VALIDATION_TURB_MODELS_BASE_H

#include <magic_enum/magic_enum.hpp>
#include <fmt/format.h>

#include "../base.h"
#include "../../core/enums.h"
#include "../../core/utils.h"

namespace ventusgen::validation::spec {
    // The functions placed here are somewhat generic.
    inline constexpr std::string_view nwtc_models = R"(""NWTCUP", "SMOOTH", "WF_UPW", "WF_07D", and "WF_14D")";
    inline const auto nwtc_pos_default_msg = fmt::format(R"(must be a positive number, or "DEFAULT", for [TurbModel] is one of {}.)", nwtc_models);

    inline void validate_profiles(const Met &met, StatusAggregator& collector) {
        constexpr std::string_view wind_profile_msg = R"(must be one of "UNIFORM", "IEC", "PL", "LOG", "API", "USR", or "DEFAULT".)";
        const auto wind_profiles = {"UNIFORM", "PL", "LOG", "IEC",  "API", "USR", "DEFAULT"};
        collector += validate(met.wind_profile_type, VAR.ione_of(wind_profiles), wind_profile_msg);
    }

    inline void validate_uref(const Met &met, StatusAggregator& collector) {
        // USR and TS wind profiles force-override URef, so they need to be excluded.
        const auto needs_uref = !when(met.wind_profile_type, "USR");
        collector += validate_if(needs_uref, met.u_ref, VAR > 0, pos_msg);
    }

    // Models whose Reynolds-stress scaling consumes the profile reference speed
    // u_ref.  For a USR profile only these need RefHt; the other models ignore
    // u_ref (TurbSim 5.0.0: IECKAI + USR output is bit-identical for RefHt 100
    // vs 150, NWTCUP + USR changes).
    inline bool model_consumes_uref(const TomlPair& turb_model) {
        return when(turb_model, {"NWTCUP", "SMOOTH", "WF_UPW", "WF_07D", "WF_14D", "USRINP"});
    }

    inline void validate_ref_ht(const Met &met, StatusAggregator& collector) {
        const auto needs_ref_ht = !when(met.wind_profile_type, "USR") || model_consumes_uref(met.turb_model);
        collector += validate_if(needs_ref_ht, met.ref_ht, VAR > 0, pos_msg);
    }

    inline void validate_latitude(const NonIecMet& non_iec_met, StatusAggregator& collector) {
        // Mod: Latitude is validated only when it is truly needed, and latitude is used only for computing zi.
        // That is, it is needed only when the model requires zi and zi is default.
        // Currently needed by: "NWTCUP", "WF_UPW", "WF_07D", "WF_14D", "SMOOTH"
        const auto needs_latitude = when(non_iec_met.zi, "DEFAULT");
        const auto latitude_rule = VAR.between(-90, -5) || VAR.between(5, 90) || is_default;
        const auto latitude_msg = fmt::format(R"(must be in [-90, -5] or [5, 90], or "DEFAULT", for [TurbModel] is one of {}.)", nwtc_models);
        collector += validate_if(needs_latitude, non_iec_met.latitude, latitude_rule, latitude_msg);
    }

    inline void validate_ustar(const NonIecMet& non_iec_met, StatusAggregator& collector) {
        // "NWTCUP", "WF_UPW", "WF_07D", "WF_14D", "SMOOTH" need to call this.
        const auto ustar_msg = fmt::format(R"({}, for [TurbModel] is one of {}.)", pos_or_default_msg, nwtc_models);
        collector += validate(non_iec_met.u_star, VAR > 0 || is_default, ustar_msg);
    }

    inline void validate_zi(const NonIecMet& non_iec_met, StatusAggregator& collector) {
        // "NWTCUP", "WF_UPW", "WF_07D", "WF_14D", "SMOOTH" need to call this.
        collector += validate(non_iec_met.zi, VAR > 0 || is_default, nwtc_pos_default_msg);
    }

    inline void validate_pc(const NonIecMet& non_iec_met, StatusAggregator& collector)
    {
        const auto pc_msg = fmt::format(R"(must be a number, "DEFAULT" or "NONE", for [TurbModel] is one of "USRINP", {}.)", nwtc_models);
        collector += validate(non_iec_met.pc_uw, is_real || VAR.ione_of({"DEFAULT", "NONE"}), pc_msg);
        collector += validate(non_iec_met.pc_uv, is_real || VAR.ione_of({"DEFAULT", "NONE"}), pc_msg);
        collector += validate(non_iec_met.pc_vw, is_real || VAR.ione_of({"DEFAULT", "NONE"}), pc_msg);
    }

    inline void validate_z0_log_profile(const Met &met, StatusAggregator& collector)
    {
        // Mod: Check only under LOG/IEC wind profiles.
        const auto use_log = when(met.wind_profile_type, {"LOG", "IEC"});
        const auto z0_log_msg = fmt::format(
            R"({}, for [TurbModel] is one of "IECKAI", "IECVKM", "API", "USRINP", and "NONE", )"
            R"(when [WindProfileType] == "LOG" or "IEC".)",
            pos_or_default_msg
        );
        collector += validate_if(use_log, met.z0, VAR > 0 || is_default, z0_log_msg);
    }

    inline void validate_z0(const Met &met, StatusAggregator& collector)
    {
        collector += validate(met.z0, VAR > 0 || is_default, nwtc_pos_default_msg);
    }

    inline void warn_rich_no_force_zero(const NonIecMet& non_iec_met, StatusAggregator& collector)
    {
        constexpr std::string_view force_zero_richno_msg = R"(Value will be ignored and overwritten with 0, for [TurbModel] is one of "IECKAI", "IECVKM", and "API"; this model uses the neutral value. )"
                                       R"(It is NOT recommended to rely on this implicit behavior.)";
        collector += warn(non_iec_met.rich_no, !(VAR == 0), force_zero_richno_msg, Severity::coercion);
    }


    namespace expl {
        constexpr auto ventus_model_names = magic_enum::enum_names<VentusModel>();

        inline std::string ventus_models_str()
        {
            std::array<std::string, ventus_model_names.size()> names;
            for (int i = 0; i != ventus_model_names.size(); ++i) {
                names[i] = utils::to_upper_copy(ventus_model_names[i]);
            }
            return fmt::format("{}", fmt::join(names, ", "));
        }

        inline void validate_profiles_expl(const Met &met, StatusAggregator& collector)
        {
            const auto explicit_wind_profiles = {"UNIFORM", "PL", "LOG", "IEC", "API", "USR"};
            const auto explicit_wind_profile_rule = VAR.ione_of(explicit_wind_profiles);
            const auto explicit_wind_profile_msg = fmt::format(R"(for [TurbModel] is one of {}, [WindProfileType] needs to be set explicitly, )"
                                                               R"(as one of "UNIFORM", "PL", "LOG", "IEC", "API", and "USR".)", ventus_models_str());
            collector += validate(met.wind_profile_type, explicit_wind_profile_rule, explicit_wind_profile_msg);
        }
    }


}

#endif // VENTUSGEN_VALIDATION_TURB_MODELS_BASE_H
