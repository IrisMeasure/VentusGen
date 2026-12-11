//
// Validates main input parameters for TurbSim and dispatches validation for runtime, model, turbulence, coherence, and misc options.

#include "main_inputs.h"

#include <algorithm>
#include <functional>
#include <string>

#include <magic_enum/magic_enum.hpp>

#include "base.h"
#include "validate_ventus.h"
#include "../core/constants.h"
#include "../core/enums.h"
#include "../core/utils.h"
#include "../process/common.h"
#include "../process/spec_related.h"
#include "../io/input/input_parameters.h"
#include "../predicate/predicate.h"
#include "turb_models/turb_models.h"


namespace ventusgen::validation {
    static void validate_runtime_options(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto& ro = inputs.runtime_options;

        // collector += validate(ro.echo, is_bool, bool_msg);
        collector += validate(ro.rand_seed, is_int, int_msg);

        constexpr std::string_view prng_message = R"(must be one of "RANLUX", "XOSHIRO256PP", or "PHILOX".)";
        collector += validate(ro.prng, VAR.ione_of({"RANLUX", "XOSHIRO256PP", "PHILOX"}), prng_message);

#ifndef ENABLE_CUDA
        // Philox is a GPU-only backend (cuRAND Philox4_32_10) and has no host
        // implementation, so reject it up front instead of failing later.
        // See docs/input_reference.md.
        constexpr std::string_view philox_cpu_message =
            R"("PHILOX" is available in CUDA builds only; this build has no CUDA support. Use "RANLUX" or "XOSHIRO256PP".)";
        collector += validate(ro.prng, VAR.nieq("PHILOX"), philox_cpu_message);
#endif

        collector += validate(ro.wr_bhhtp, is_bool, bool_msg);  // .bin, Binary Hub-Height Turbulence Parameters
        collector += validate(ro.wr_fhhtp, is_bool, bool_msg);  // .dat, Formatted Hub-Height Turbulence Parameters
        collector += validate(ro.wr_adhh, is_bool, bool_msg);   // .hh,  AeroDyn Hub-Height Files
        collector += validate(ro.wr_adff, is_bool, bool_msg);   // .bts, AeroDyn Full-Field Files
        collector += validate(ro.wr_blff, is_bool, bool_msg);   // .wnd, Bladed-Style Full-Field Files,
        collector += validate(ro.wr_adtwr, is_bool, bool_msg);  // .twr, AeroDyn Tower Points
        collector += validate(ro.wr_fmtff, is_bool, bool_msg);  // .u, .v, .w, Formatted Full-Field Files
        collector += validate(ro.wr_hawcff, is_bool, bool_msg); // -u/v/w.bin, HAWC Full-Field Files
        collector += validate(ro.wr_act, is_bool, bool_msg);    // .cts, Coherent Turbulence Time Steps

        const auto& met = inputs.meteorological_boundary_conditions;

        constexpr std::string_view wr_act_unsupported_msg =
            "coherent turbulence .cts output is not supported; set [WrACT] to false.";
        constexpr std::string_view wr_act_ignored_msg =
            "TurbSim does not generate a .cts file for this turbulence model; "
            "also, this version of VentusGen doesn't support .cts output. This output channel will be ignored.";

        const bool is_coherent_model = when(met.turb_model, "NWTCUP")
                                    || when(met.turb_model, "SMOOTH")
                                    || when(met.turb_model, "WF_UPW")
                                    || when(met.turb_model, "WF_07D")
                                    || when(met.turb_model, "WF_14D");

        collector += validate_if(is_coherent_model, ro.wr_act, VAR == false, wr_act_unsupported_msg);
        collector += warn_if(!is_coherent_model, ro.wr_act, VAR == true, wr_act_ignored_msg);

        const bool has_output = when(ro.wr_bhhtp, true)
                               || when(ro.wr_fhhtp, true)
                               || when(ro.wr_adhh, true)
                               || when(ro.wr_adff, true)
                               || when(ro.wr_blff, true)
                               || when(ro.wr_adtwr, true)
                               || when(ro.wr_fmtff, true)
                               || when(ro.wr_hawcff, true);

        const auto has_output_result = has_output ? Status{} : Status{Severity::fatal, "You have requested no output."} ;
        collector += has_output_result;

        constexpr std::string_view scale_iec_msg = "must be 0, 1, or 2";
        collector += validate(ro.scale_iec, VAR.one_of({0, 1, 2}), scale_iec_msg);

        const auto no_full_field = when(ro.wr_adff, false) && when(ro.wr_blff, false);
        // todo: supports .ech and .cts files in the future?

        // constexpr std::string_view write_ech_msg = ".ech file has been required, however, this output format is currently not supported.";
        // collector += warn(ro.echo, VAR == true, write_ech_msg, Severity::warning);

        constexpr std::string_view write_twr_msg = "tower points have been required, however, no full-field output has been required. "
                                                   "AeroDyn Full-Field files (.bts) will be generated to contain the tower points."
                                                   "That is, [WrADFF] will be overwritten by true. It is NOT recommended to rely on this implicit behavior.";
        collector += warn_if(no_full_field, ro.wr_adtwr, VAR == true, write_twr_msg, Severity::coercion);

        // Mod: In TurbSim, TurbModel == API + scale_iec != 0 -> Fatal. Changed to not report error/warning.
    }

    static void validate_model(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto& model = inputs.turbine_model_specifications;

        // todo: Remove the restriction that grid size >= 2; positive values are sufficient.
        collector += validate(model.num_grid_z, is_int && VAR >= 2, "must be integer and >= 2");
        collector += validate(model.num_grid_y, is_int && VAR >= 2, "must be integer and >= 2");
        collector += validate(model.time_step, VAR > 0, pos_msg);
        collector += validate(model.analysis_time, VAR > 0, pos_msg);
        collector += validate(model.usable_time, VAR > 0 || VAR.ieq("ALL"), R"(must be a number > 0; or "All")");
        collector += validate(model.hub_ht, VAR > 0, pos_msg);
        collector += validate(model.grid_height, VAR > 0, pos_msg);
        collector += validate(model.grid_width, VAR > 0, pos_msg);

        collector += validate(model.v_flow_ang, VAR.between(-45, 45), "must be a number in range [-45, 45]");
        collector += validate(model.h_flow_ang, is_real, number_msg);
        collector += validate(model.hub_ht, model.grid_height, VAR0 >= VAR1 * 0.5, "[Hub_Ht] must higher than 0.5 * [GridHeight]");
    }

    static void validate_turb_model(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &met = inputs.meteorological_boundary_conditions;
        const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        // Validate wind spectrum
        constexpr auto turb_models = magic_enum::enum_names<TurbModel>();
        const auto turb_model_rule = VAR.ione_of(turb_models);
        const auto turb_model_msg = fmt::format("must be one of {}.", utils::normalize(utils::join_container(turb_models)));
        collector += validate(met.turb_model, turb_model_rule, turb_model_msg);

        if (when(met.turb_model, "IECKAI")) { spec::validate_ieckai(inputs, collector); }
        else if (when(met.turb_model, "IECVKM")) { spec::validate_iecvkm(inputs, collector); }
        else if (when(met.turb_model, {"USRINP", "UEXPR", "HDEXPR"})) { spec::validate_user_spec(inputs, collector); }
        else if (when(met.turb_model, "API"))    { spec::validate_api(inputs, collector); }
        else if (when(met.turb_model, "NWTCUP")) { spec::validate_nwtcup(inputs, collector); }
        else if (when(met.turb_model, "NONE"))   { spec::validate_none(inputs, collector); }
        else if (when(met.turb_model, {"SMOOTH", "WF_07D", "WF_14D", "WF_UPW"})) { spec::validate_nwtc(inputs, collector); }
        else if (when(met.turb_model, "Mann")) {spec::validate_mann(inputs, collector); }

        // If the wind profile is USR, an additional input file is required
        const auto needs_profile_path = when(met.wind_profile_type, "USR");
        collector += validate_if(needs_profile_path, met.profile_file, is_string && VAR != "",
            R"(must be a non-empty string for [WindProfileType] == "USR")");

        // This is actually unrelated to the specific wind spectrum, but rather a property of the wind profile
        const auto needs_pl_exp = when(met.wind_profile_type, {"PL", "IEC"});
        const auto pl_exp_msg = R"(must be a real number; or "DEFAULT", for [WindProfileType] == "PL" or "IEC".)";
        collector += validate_if(needs_pl_exp, met.pl_exp, is_real || is_default, pl_exp_msg);

        // rich_no
        collector += validate(non_iec_met.rich_no, is_real, number_msg);
    }

    static void validate_coherence(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &coh = inputs.spatial_coherence_parameters;

        // u allows API
        const auto u_coh_rule = VAR.ione_of({"GENERAL", "IEC", "API", "NONE", "DEFAULT"});
        const auto u_coh_msg = R"(must be one of "GENERAL", "IEC", "API", "NONE", or "DEFAULT")";
        collector += validate(coh.sc_mod1, u_coh_rule, u_coh_msg);

        // vw does not allow API
        const auto is_sc2_api = when(coh.sc_mod2, "API");
        const auto vw_coh_rule = VAR.ione_of({"GENERAL", "IEC", "NONE", "DEFAULT"});
        const auto sc23_api_err_msg = R"(this value is valid only for the u-component [ScMod1]; valid values are "GENERAL", "IEC", "NONE", and "DEFAULT".)";
        const auto uv_coh_msg = R"(must be one of "GENERAL", "IEC", "NONE", or "DEFAULT")";
        collector += validate_if(is_sc2_api, coh.sc_mod2, vw_coh_rule, sc23_api_err_msg);
        collector += validate_if(!is_sc2_api, coh.sc_mod2, vw_coh_rule, uv_coh_msg);

        const auto is_sc3_api = when(coh.sc_mod3, "API");
        collector += validate_if(is_sc3_api, coh.sc_mod3, vw_coh_rule, sc23_api_err_msg);
        collector += validate_if(!is_sc3_api, coh.sc_mod3, vw_coh_rule, uv_coh_msg);

        collector += validate(coh.coh_exp, VAR >= 0 || VAR.ieq("DEFAULT"), non_neg_or_default_msg);

        const auto inc_dec_rule = (is_pos_first_array && pred::size_eq<vec1d>(2)) || VAR.ieq("DEFAULT");
        const auto inc_dec_msg = R"(must be an array containing a positive decrement and an arbitrary offset, such as [IecDec1/2/3] = [12.0, 0.353E-03], or "DEFAULT")";
        collector += validate(coh.inc_dec1, inc_dec_rule, inc_dec_msg);
        collector += validate(coh.inc_dec2, inc_dec_rule, inc_dec_msg);
        collector += validate(coh.inc_dec3, inc_dec_rule, inc_dec_msg);
    }

    static void validate_misc(const InputParameters& inputs, StatusAggregator& collector)
    {
        const auto &ro = inputs.runtime_options;
        const auto &model = inputs.turbine_model_specifications;
        const auto &met = inputs.meteorological_boundary_conditions;

        const bool is_api = when(met.turb_model, "API");
        constexpr std::string_view one_hour_msg =
            R"([TurbModel] == "API" assumes URef is the 1-hour mean wind speed, even though [AnalysisTime] does not equal 3600 seconds.)";
        collector += warn_if(is_api, model.analysis_time, VAR != 3600.0, one_hour_msg);

        constexpr std::string_view ten_ref_ht_msg = "this value must be set to 10, since API model requires a 10-m reference height.";
        collector += validate_if(is_api, met.ref_ht, VAR == 10, ten_ref_ht_msg);

        const bool no_full_field = when(ro.wr_adff, false) && when(ro.wr_blff, false) && when(ro.wr_fmtff, false) && when(ro.wr_hawcff, false);
        constexpr std::string_view large_grid_msg = "You are using a large number of grid points but are not generating full-field output files.\n"
                                                    "That is, [WrADFF] (.bts), [WrBLFF] (.wnd), [WrFMTFF] (.u/.v/.w), [WrHAWCFF] (-u/v/w.bin) are all set to false.\n"
                                                    "The simulation will run faster if you reduce the number of points on the grid.";
        const BinaryPredicate<int64, int64> large_grid_rule = [] (const int64 y, const int64 z) { return y * z > 250; };
        collector += warn_if(no_full_field, model.num_grid_y, model.num_grid_z, large_grid_rule, large_grid_msg);

        // Mod: Can EWM use 1h?
    }

    // Disabled: this validator calls get_turb_model(), which dereferences an
    // empty std::optional when [TurbModel] is invalid. Validation accumulates
    // fatal statuses without aborting, so the call can run before the verdict
    // and that dereference is undefined behavior. Re-enable once
    // get_turb_model() returns a checked optional/Result.
    //
    // static void validate_profile_domain(const InputParameters& inputs, StatusAggregator& collector)
    // {
    //     const auto& model = inputs.turbine_model_specifications;
    //     const auto& met = inputs.meteorological_boundary_conditions;
    //     const auto profile = utils::as_string(met.wind_profile_type, utils::TextCase::upper);
    //     if (profile != "IEC" && profile != "LOG") { return; }
    //
    //     const auto num_z = utils::as_int(model.num_grid_z);
    //     const auto grid_height = utils::as_real(model.grid_height);
    //     const auto grid_width = utils::as_real(model.grid_width);
    //     const auto hub_ht = utils::as_real(model.hub_ht);
    //     const auto z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(get_turb_model(inputs)));
    //     if (num_z < 2 || grid_height <= 0.0_r || grid_width <= 0.0_r || z0 <= 0.0_r) { return; }
    //
    //     const real_t rotor_diameter = std::min(grid_width, grid_height);
    //     const real_t z_res = grid_height / static_cast<real_t>(num_z - 1);
    //     const real_t nominal_top = hub_ht + 0.5_r * rotor_diameter;
    //     const real_t bottom = std::max(
    //         nominal_top - z_res * static_cast<real_t>(num_z - 1), runtime::ground_tol);
    //
    //     if (bottom < z0) {
    //         collector += Status{Severity::warning, fmt::format(
    //             "Grid bottom ({:.6g} m) is below Z0 ({:.6g} m) for [WindProfileType] == \"{}\"; "
    //             "the log-law profile is outside its validity range. Near-ground mean values are floored at 0 ",
    //             bottom, z0, profile)};
    //     }
    // }

    StatusAggregator validate_main_inputs(const InputParameters& inputs)
    {
        StatusAggregator vc{};

        validate_runtime_options(inputs, vc);
        validate_model(inputs, vc);
        validate_turb_model(inputs, vc);
        // Disabled: see the note above validate_profile_domain().
        // validate_profile_domain(inputs, vc);
        validate_coherence(inputs, vc);
        validate_misc(inputs, vc);
        ventus::validation::validate_ventus_options(inputs.ventus_options, vc);

        return vc;
    }
}
