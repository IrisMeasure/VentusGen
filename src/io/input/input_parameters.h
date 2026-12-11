// The `InputParameters` is a struct that holds the deserialization result,
// with the concrete deserialized data stored in a {key: std::variant} (TomlPair) format.
// For compatibility reasons, most keys are sourced from the original Turbsim.

#ifndef VENTUSGEN_IO_INPUT_INPUT_PARAMETERS_H
#define VENTUSGEN_IO_INPUT_INPUT_PARAMETERS_H

#include <string_view>
#include <variant>

#include "../../core/aliases.h"
#include "../../dataframe/dataframe.h"

namespace ventusgen {
    struct Runtime
    {
        static constexpr std::string_view title = "Runtime Options";
        // TomlPair echo = {"Echo", {}};
        TomlPair rand_seed = {"RandSeed", {}};
        TomlPair prng = {"pRNG", {}};
        TomlPair wr_bhhtp = {"WrBHHTP", {}};
        TomlPair wr_fhhtp = {"WrFHHTP", {}};
        TomlPair wr_adhh = {"WrADHH", {}};
        TomlPair wr_adff = {"WrADFF", {}};
        TomlPair wr_blff = {"WrBLFF", {}};
        TomlPair wr_adtwr = {"WrADTWR", {}};
        TomlPair wr_hawcff = {"WrHAWCFF", {}};
        TomlPair wr_fmtff = {"WrFMTFF", {}};
        TomlPair wr_act = {"WrACT", {}};
        TomlPair scale_iec = {"ScaleIEC", {}};
    };

    struct TurbineSpec
    {
        static constexpr std::string_view title = "Turbine/Model Specifications";
        TomlPair num_grid_z = {"NumGrid_Z", {}};
        TomlPair num_grid_y = {"NumGrid_Y", {}};
        TomlPair time_step = {"TimeStep", {}};
        TomlPair analysis_time = {"AnalysisTime", {}};
        TomlPair usable_time = {"UsableTime", {}};
        TomlPair hub_ht = {"HubHt", {}};
        TomlPair grid_height = {"GridHeight", {}};
        TomlPair grid_width = {"GridWidth", {}};
        TomlPair v_flow_ang = {"VFlowAng", {}};
        TomlPair h_flow_ang = {"HFlowAng", {}};
    };

    struct Met
    {
        static constexpr std::string_view title = "Meteorological Boundary Conditions";
        TomlPair turb_model = {"TurbModel", {}};
        TomlPair user_file = {"UserFile", {}};
        TomlPair iec_standard = {"IECstandard", {}};
        TomlPair iec_turb_c = {"IECturbc", {}};
        TomlPair iec_wind_type = {"IEC_WindType", {}};
        TomlPair etm_c = {"ETMc", {}};
        TomlPair wind_profile_type = {"WindProfileType", {}};
        TomlPair profile_file = {"ProfileFile", {}};
        TomlPair ref_ht = {"RefHt", {}};
        TomlPair u_ref = {"URef", {}};
        TomlPair pl_exp = {"PLExp", {}};
        TomlPair z0 = {"Z0", {}};
    };

    struct NonIecMet
    {
        static constexpr std::string_view title = "Non-IEC Meteorological Boundary Conditions";
        TomlPair latitude = {"Latitude", {}};
        TomlPair rich_no = {"RICH_NO", {}};
        TomlPair u_star = {"UStar", {}};
        TomlPair zi = {"ZI", {}};
        TomlPair pc_uw = {"PC_UW", {}};
        TomlPair pc_uv = {"PC_UV", {}};
        TomlPair pc_vw = {"PC_VW", {}};
    };

    struct SpatialCoherence
    {
        static constexpr std::string_view title = "Spatial Coherence Parameters";
        TomlPair sc_mod1 = {"SCMod1", {}};
        TomlPair sc_mod2 = {"SCMod2", {}};
        TomlPair sc_mod3 = {"SCMod3", {}};
        TomlPair inc_dec1 = {"InCDec1", {}};
        TomlPair inc_dec2 = {"InCDec2", {}};
        TomlPair inc_dec3 = {"InCDec3", {}};
        TomlPair coh_exp = {"CohExp", {}};
    };

    struct UserSpectra
    {
        static constexpr std::string_view title = "User-Defined Spectra";
        TomlPair num_usr_f = {"NumUSRf", {}};
        TomlPair spec_scale1 = {"SpecScale1", {}};
        TomlPair spec_scale2 = {"SpecScale2", {}};
        TomlPair spec_scale3 = {"SpecScale3", {}};
    };

    struct UserProfile
    {
        static constexpr std::string_view title = "User-Defined Profile";
        TomlPair num_usr_z = {"NumUSRz", {}};
        TomlPair std_scale1 = {"StdScale1", {}};
        TomlPair std_scale2 = {"StdScale2", {}};
        TomlPair std_scale3 = {"StdScale3", {}};
    };

    struct VentusOptions
    {
        static constexpr std::string_view title = "VentusGen Options";
        TomlPair parallelism = {"Parallelism", {}};
        // One input key for the noise construction. It maps onto the two flags
        // consumed by the RNG layer (RuntimeContext::ts_compat and
        // RuntimeContext::exact_gaussian); see get_runtime_context().
        TomlPair noise_mode = {"NoiseMode", {}};
    };

    struct MannParameters
    {
        static constexpr std::string_view title = "Mann Parameters";
        TomlPair ae = {"ae", {}};
        TomlPair l_scale = {"LScale", {}};
        TomlPair gamma = {"Gamma", {}};
        TomlPair sinc_thres = {"SincThres", {}};
        TomlPair aperiodic_x = {"Aperiodic_X", {}};
        TomlPair aperiodic_y = {"Aperiodic_Y", {}};
        TomlPair aperiodic_z = {"Aperiodic_Z", {}};
    };

    struct UserData
    {
        DataFrame model_df {};
        DataFrame profile_df {};
        std::string expr {};
    };

    struct InputParameters
    {
        Runtime runtime_options {};
        TurbineSpec turbine_model_specifications {};
        Met meteorological_boundary_conditions {};
        NonIecMet non_iec_meteorological_boundary_conditions {};
        SpatialCoherence spatial_coherence_parameters {};
        UserSpectra user_defined_spectra {};
        UserProfile user_defined_profile {};
        VentusOptions ventus_options {};
        MannParameters mann_parameters {};
    };
}

#endif // VENTUSGEN_IO_INPUT_INPUT_PARAMETERS_H
