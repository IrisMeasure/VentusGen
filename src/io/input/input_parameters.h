// The `InputParameters` is a struct that holds the deserialization result,
// with the concrete deserialized data stored in a {key: std::variant} (TomlPair) format.
// For compatibility reasons, most keys are sourced from the original Turbsim.

#ifndef VENTUSGEN_IO_INPUT_INPUT_PARAMETERS_H
#define VENTUSGEN_IO_INPUT_INPUT_PARAMETERS_H

#include <string_view>
#include <variant>

#include "../../core/aliases.h"
#include "../../dataframe/dataframe.h"
#include "user_data.h"

namespace ventusgen {
    // Convention: a TomlPair with an initial value is optional and that value is used
    // when the key is absent; a TomlPair left at `{}` is required, because a missing
    // key stays monostate and fails validation.
    //
    // Input-schema version of the deck. The loader accepts any value in
    // [1, input_schema_version] and rejects anything newer, because a deck written
    // for a later format may use keys this build does not know yet.
    inline constexpr int64 input_schema_version = 2;

    struct Runtime
    {
        static constexpr std::string_view title = "Runtime Options";
        // TomlPair echo = {"Echo", {}};
        TomlPair rand_seed = {"RandSeed", {}};
        TomlPair prng = {"pRNG", {}};
        TomlPair wr_bhhtp = {"WrBHHTP", default_bool(false)};
        TomlPair wr_fhhtp = {"WrFHHTP", default_bool(false)};
        TomlPair wr_adhh = {"WrADHH", default_bool(false)};
        TomlPair wr_adff = {"WrADFF", default_bool(false)};
        TomlPair wr_blff = {"WrBLFF", default_bool(false)};
        TomlPair wr_adtwr = {"WrADTWR", default_bool(false)};
        TomlPair wr_hawcff = {"WrHAWCFF", default_bool(false)};
        TomlPair wr_fmtff = {"WrFMTFF", default_bool(false)};
        TomlPair wr_act = {"WrACT", default_bool(false)};
        TomlPair scale_iec = {"ScaleIEC", default_int(0)};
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
        TomlPair v_flow_ang = {"VFlowAng", default_real(0.0)};
        TomlPair h_flow_ang = {"HFlowAng", default_real(0.0)};
    };

    struct Met
    {
        static constexpr std::string_view title = "Meteorological Boundary Conditions";
        TomlPair turb_model = {"TurbModel", {}};
        TomlPair user_file = {"UserFile", {}};
        TomlPair iec_standard = {"IECstandard", {}};
        TomlPair iec_turb_c = {"IECturbc", {}};
        TomlPair iec_wind_type = {"IEC_WindType", {}};
        TomlPair etm_c = {"ETMc", default_str("DEFAULT")};
        TomlPair wind_profile_type = {"WindProfileType", {}};
        TomlPair profile_file = {"ProfileFile", {}};
        TomlPair ref_ht = {"RefHt", {}};
        TomlPair u_ref = {"URef", {}};
        // These three accept the literal "DEFAULT", which is
        // also what a deck gets when it leaves them out.
        TomlPair pl_exp = {"PLExp", default_str("DEFAULT")};
        TomlPair z0 = {"Z0", default_str("DEFAULT")};
    };

    struct NonIecMet
    {
        static constexpr std::string_view title = "Non-IEC Meteorological Boundary Conditions";
        TomlPair latitude = {"Latitude", default_str("DEFAULT")};
        // Neutral stratification is the one value that is meaningful for every model:
        // IECKAI/IECVKM/API force 0, NWTCUP clamps into [-1, 1], and every consumer
        // already falls back to 0 for a missing value (as_real_opt(...).value_or(0)).
        TomlPair rich_no = {"RICH_NO", default_real(0.0)};
        TomlPair u_star = {"UStar", default_str("DEFAULT")};
        TomlPair zi = {"ZI", default_str("DEFAULT")};
        TomlPair pc_uw = {"PC_UW", default_str("DEFAULT")};
        TomlPair pc_uv = {"PC_UV", default_str("DEFAULT")};
        TomlPair pc_vw = {"PC_VW", default_str("DEFAULT")};
    };

    struct SpatialCoherence
    {
        static constexpr std::string_view title = "Spatial Coherence Parameters";
        TomlPair sc_mod1 = {"SCMod1", default_str("DEFAULT")};
        TomlPair sc_mod2 = {"SCMod2", default_str("DEFAULT")};
        TomlPair sc_mod3 = {"SCMod3", default_str("DEFAULT")};
        TomlPair inc_dec1 = {"InCDec1", default_str("DEFAULT")};
        TomlPair inc_dec2 = {"InCDec2", default_str("DEFAULT")};
        TomlPair inc_dec3 = {"InCDec3", default_str("DEFAULT")};
        TomlPair coh_exp = {"CohExp", default_str("DEFAULT")};
    };

    struct UserSpectra
    {
        static constexpr std::string_view title = "User-Defined Spectra";
        TomlPair num_usr_f = {"NumUSRf", {}};
        TomlPair spec_scale1 = {"SpecScale1", default_real(1.0)};
        TomlPair spec_scale2 = {"SpecScale2", default_real(1.0)};
        TomlPair spec_scale3 = {"SpecScale3", default_real(1.0)};
    };

    struct UserProfile
    {
        static constexpr std::string_view title = "User-Defined Profile";
        TomlPair num_usr_z = {"NumUSRz", {}};
        TomlPair std_scale1 = {"StdScale1", default_real(1.0)};
        TomlPair std_scale2 = {"StdScale2", default_real(1.0)};
        TomlPair std_scale3 = {"StdScale3", default_real(1.0)};
    };

    struct VentusOptions
    {
        static constexpr std::string_view title = "VentusGen Options";
        // Whole table optional; every default here is part of the public input
        // contract and only changes with a minor release. Parallelism
        // defaults to 1 rather than 0: 0 is the explicit "use every logical core".
        TomlPair parallelism = {"Parallelism", default_int(1)};
        // One input key for the noise construction. It maps onto the two flags
        // consumed by the RNG layer (`RngSpec::ts_compat` and
        // `RngSpec::exact_gaussian`, resolved by `resolve_rng`).
        TomlPair noise_mode = {"NoiseMode", default_str("TurbSim")};
        // Coherence-matrix factorization extension: "none" keeps the 0.1.0 dense
        // Cholesky, "SparseLLT" enables the sparse strategy. The identity
        // shortcut is analytic and always active, so it has no key.
        TomlPair extended_method = {"ExtendedMethod", default_str("none")};
        // Drop tolerance for the sparse path: entries with |coh| <= SparseTol are
        // left out of the sparse matrix. 0 keeps only the hard zeros.
        TomlPair sparse_tol = {"SparseTol", default_real(0.0)};
        // Lower-triangle density below which the sparse path is chosen
        // (default 0.05; measured: 0.05 is faster and bit-identical to dense on
        // the 37x37/660 s IECKAI cases, while 0.25 loses time at 10-25 m/s).
        TomlPair sparse_density = {"SparseDensity", default_real(0.05)};
        // Schema of the deck itself. Optional: absent means "the version this build
        // implements". Declaring an older version keeps that version's defaults once
        // they start to differ between releases.
        TomlPair schema_version = {"SchemaVersion", default_int(input_schema_version)};
    };

    struct MannParameters
    {
        static constexpr std::string_view title = "Mann Parameters";
        TomlPair ae = {"ae", {}};
        TomlPair l_scale = {"LScale", {}};
        TomlPair gamma = {"Gamma", {}};
        TomlPair sinc_thres = {"SincThres", default_real(3.0)};
        TomlPair aperiodic_x = {"Aperiodic_X", default_bool(false)};
        TomlPair aperiodic_y = {"Aperiodic_Y", default_bool(true)};
        TomlPair aperiodic_z = {"Aperiodic_Z", default_bool(true)};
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
