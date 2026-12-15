// A set of functions for inserting deserialized, strongly-typed TOML objects into `InputParameters`.

#include "parameter_loader.h"

#include <algorithm>
#include <array>
#include <ranges>
#include <string>
#include <variant>
#include <fmt/format.h>
#include <fmt/ranges.h>

#include "../../result/result.h"


namespace ventusgen {
    // toml::node -> TomlVariant
    static TomlVariant to_variant(const toml::node_view<const toml::node> node)
    {
        if (auto v = node.value_exact<int64>()) { return *v; }
        if (auto v = node.value_exact<double>()) { return *v; }
        if (auto v = node.value_exact<bool>()) { return *v; }
        if (const auto arr = node.as_array()) {
            vec1d vec;
            vec.reserve(arr->size());
            for (const auto& elem : *arr) {
                if (auto d = elem.value<double>()) { vec.push_back(*d); }
                else { return std::monostate{}; }
            }
            return vec;
        }
        if (auto s = node.value_exact<std::string>()) { return *s; }
        return std::monostate{};
    }

    template <typename StructType, typename... MemberPtrs>
    static void load_table_to_struct(const toml::table& table, StructType& params, MemberPtrs... ptrs)
    {
        const std::array<std::string_view, sizeof...(MemberPtrs)> known_keys{(params.*ptrs).first...};

        // Unknown keys used to be ignored without notice, so a typo silently fell
        // back to the default value. Report them instead; the value itself is
        // still ignored (forward compatibility with newer input decks).
        for (const auto& [key, unused_node] : table) {
            (void) unused_node;
            if (std::ranges::find(known_keys, key.str()) == known_keys.end()) {
                fmt::print(stderr, "Warning: unknown key in [{}]: \"{}\" is ignored.\n", StructType::title,
                           key.str());
            }
        }

        auto assign_if_exists = [&](auto ptr) {
            const auto key = (params.*ptr).first;
            if (const auto node = (table)[key]) { (params.*ptr).second = to_variant(node); }
        };

        (assign_if_exists(ptrs), ...);
    }

    static Runtime load_runtime_options(const toml::table& table)
    {
        Runtime params;
        load_table_to_struct(table, params,
                             // &Runtime::echo,
                             &Runtime::rand_seed,
                             &Runtime::prng,
                             &Runtime::wr_bhhtp,
                             &Runtime::wr_fhhtp,
                             &Runtime::wr_adhh,
                             &Runtime::wr_adff,
                             &Runtime::wr_blff,
                             &Runtime::wr_adtwr,
                             &Runtime::wr_fmtff,
                             &Runtime::wr_hawcff,
                             &Runtime::wr_act,
                             &Runtime::scale_iec
        );
        return params;
    }

    static TurbineSpec load_turbine_model_specifications(const toml::table& table)
    {
        TurbineSpec params;
        load_table_to_struct(table, params,
                             &TurbineSpec::num_grid_z,
                             &TurbineSpec::num_grid_y,
                             &TurbineSpec::time_step,
                             &TurbineSpec::analysis_time,
                             &TurbineSpec::usable_time,
                             &TurbineSpec::hub_ht,
                             &TurbineSpec::grid_height,
                             &TurbineSpec::grid_width,
                             &TurbineSpec::v_flow_ang,
                             &TurbineSpec::h_flow_ang
        );
        return params;
    }

    static Met load_meteorological_boundary_conditions(const toml::table& table)
    {
        Met params;
        load_table_to_struct(table, params,
                             &Met::turb_model,
                             &Met::user_file,
                             &Met::iec_standard,
                             &Met::iec_turb_c,
                             &Met::iec_wind_type,
                             &Met::etm_c,
                             &Met::wind_profile_type,
                             &Met::profile_file,
                             &Met::ref_ht,
                             &Met::u_ref,
                             &Met::pl_exp,
                             &Met::z0
        );
        return params;
    }

    static NonIecMet load_non_iec_meteorological_boundary_conditions(const toml::table& table)
    {
        NonIecMet params;
        load_table_to_struct(table, params,
                             &NonIecMet::latitude,
                             &NonIecMet::rich_no,
                             &NonIecMet::u_star,
                             &NonIecMet::zi,
                             &NonIecMet::pc_uw,
                             &NonIecMet::pc_uv,
                             &NonIecMet::pc_vw
        );
        return params;
    }

    static SpatialCoherence load_spatial_coherence_parameters(const toml::table& table)
    {
        SpatialCoherence params;
        load_table_to_struct(table, params,
                             &SpatialCoherence::sc_mod1,
                             &SpatialCoherence::sc_mod2,
                             &SpatialCoherence::sc_mod3,
                             &SpatialCoherence::inc_dec1,
                             &SpatialCoherence::inc_dec2,
                             &SpatialCoherence::inc_dec3,
                             &SpatialCoherence::coh_exp
        );
        return params;
    }

    static UserSpectra load_user_defined_spectra(const toml::table& table)
    {
        UserSpectra params;
        load_table_to_struct(table, params,
                             &UserSpectra::num_usr_f,
                             &UserSpectra::spec_scale1,
                             &UserSpectra::spec_scale2,
                             &UserSpectra::spec_scale3
        );
        return params;
    }

    static UserProfile load_user_defined_profile(const toml::table& table)
    {
        UserProfile params;
        load_table_to_struct(table, params,
                             &UserProfile::num_usr_z,
                             &UserProfile::std_scale1,
                             &UserProfile::std_scale2,
                             &UserProfile::std_scale3
        );
        return params;
    }

    static VentusOptions load_ventus_options(const toml::table& table)
    {
        VentusOptions params;
        load_table_to_struct(table, params,
                             &VentusOptions::parallelism,
                             &VentusOptions::noise_mode,
                             &VentusOptions::extended_method,
                             &VentusOptions::sparse_tol,
                             &VentusOptions::sparse_density,
                             &VentusOptions::schema_version
        );
        return params;
    }

    static MannParameters load_mann_parameters(const toml::table& table)
    {
        MannParameters params;
        load_table_to_struct(table, params,
                             &MannParameters::ae,
                             &MannParameters::l_scale,
                             &MannParameters::gamma,
                             &MannParameters::sinc_thres,
                             &MannParameters::aperiodic_x,
                             &MannParameters::aperiodic_y,
                             &MannParameters::aperiodic_z
        );
        return params;
    }

    static Result<toml::table> load_table(const toml::parse_result& result, std::string_view name,
                                          const bool allow_missing = false)
    {
        const auto table = result[name].as_table();
        if (!table) {
            // Tables that only carry optional keys may be left out entirely; the
            // resulting empty table leaves every key monostate, and the per-table
            // loaders decide what that means.
            if (allow_missing) { return Result<toml::table>::success(toml::table{}); }
            return Result<toml::table>::error(fmt::format("Missing [{}] table in the input file.", name));
        }
        return Result<toml::table>::success(*table);
    }

    Result<InputParameters> load_input_parameters(const toml::parse_result& parsed_toml)
    {

        InputParameters inputs {};
        std::map<std::string_view, Result<toml::table>> param_mapping;
        param_mapping.try_emplace(Runtime::title, std::move(load_table(parsed_toml, Runtime::title)));
        param_mapping.try_emplace(TurbineSpec::title, std::move(load_table(parsed_toml, TurbineSpec::title)));
        param_mapping.try_emplace(Met::title, std::move(load_table(parsed_toml, Met::title)));
        // Tables that only carry optional keys may be absent; the resulting empty
        // table leaves every key monostate, and the per-table loaders decide what
        // that means. ["Non-IEC Meteorological Boundary Conditions"] qualifies because
        // Latitude/UStar/ZI/PC_* default to "DEFAULT" and RICH_NO to 0 (neutral);
        // ["Spatial Coherence Parameters"] because SCMod1/2/3, InCDec1/2/3 and CohExp
        // all default to "DEFAULT".
        param_mapping.try_emplace(NonIecMet::title, std::move(load_table(parsed_toml, NonIecMet::title, true)));
        param_mapping.try_emplace(SpatialCoherence::title, std::move(load_table(parsed_toml, SpatialCoherence::title, true)));
        param_mapping.try_emplace(UserSpectra::title, std::move(load_table(parsed_toml, UserSpectra::title, true)));
        param_mapping.try_emplace(UserProfile::title, std::move(load_table(parsed_toml, UserProfile::title, true)));
        param_mapping.try_emplace(VentusOptions::title, std::move(load_table(parsed_toml, VentusOptions::title, true)));
        param_mapping.try_emplace(MannParameters::title, std::move(load_table(parsed_toml, MannParameters::title, true)));

        auto value_view = param_mapping | std::views::values
                      | std::views::filter([](const auto& vr) { return !vr.has_value(); });
        if (!std::ranges::empty(value_view)) {
            auto msg_view = value_view | std::views::transform([](const auto& vr) { return vr.message(); });
            return Result<InputParameters>::error(fmt::format("{}", fmt::join(msg_view, "\n")));
        }

        inputs.runtime_options = load_runtime_options(*param_mapping.at(Runtime::title));
        inputs.turbine_model_specifications = load_turbine_model_specifications(*param_mapping.at(TurbineSpec::title));
        inputs.meteorological_boundary_conditions = load_meteorological_boundary_conditions(*param_mapping.at(Met::title));
        inputs.non_iec_meteorological_boundary_conditions = load_non_iec_meteorological_boundary_conditions(*param_mapping.at(NonIecMet::title));
        inputs.spatial_coherence_parameters = load_spatial_coherence_parameters(*param_mapping.at(SpatialCoherence::title));
        inputs.user_defined_spectra = load_user_defined_spectra(*param_mapping.at(UserSpectra::title));
        inputs.user_defined_profile = load_user_defined_profile(*param_mapping.at(UserProfile::title));

        inputs.ventus_options = load_ventus_options(*param_mapping.at(VentusOptions::title));
        inputs.mann_parameters = load_mann_parameters(*param_mapping.at(MannParameters::title));

        return Result<InputParameters>::success(std::move(inputs));
    }
}
