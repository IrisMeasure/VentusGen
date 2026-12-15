//
// Resolved input specs: plain immutable data handed to the process layer.
//
// Only the resolver constructs them; downstream code reads the fields it needs
// and must not re-derive them from the input tables.  A spec carries no
// behaviour and no run-time state.
//
// ModelSpec is the model identity and is passed explicitly wherever the
// downstream branches on the model; it is deliberately not copied into the other
// specs.

#ifndef VENTUSGEN_RESOLVER_SPECS_H
#define VENTUSGEN_RESOLVER_SPECS_H

#include <array>
#include <cstdint>
#include <optional>

#include "../core/aliases.h"
#include "../core/constants.h"
#include "../core/enums.h"

namespace ventusgen::resolver {
    struct ModelSpec
    {
        TurbModel turb_model {};
        Method method {};
    };

    struct GridSpec
    {
        struct Space
        {
            real_t z_hub {};
            real_t z_top {};
            real_t z_bottom {};
            real_t dy {};
            real_t dz {};
            int64 ny {};
            int64 nz {};
            real_t left {};
            real_t right {};
            // min(GridWidth, GridHeight): the IEC profile needs the rotor
            // diameter, and taking it from the resolved geometry keeps one
            // source.  It is not reconstructed from z_top - z_bottom, which can
            // differ from GridHeight by floating-point rounding.
            real_t rotor_diameter {};
            // [WrADTWR]: the deck asks for tower points.  How many actually fit
            // below the grid bottom is still decided by the tower-grid builder.
            bool include_tower {};
        };

        // Sampling interval and the window of the time series.  n_times needs
        // u_hub (the non-periodic output window is extended by one flow pass over
        // the grid), so the composition root fills this part after the profile
        // has been evaluated.
        struct Frequency
        {
            real_t dt {};
            real_t analysis_time {};
            real_t usable_time {};
            // [UsableTime] absent ("ALL"): the whole analysis series is one
            // periodic loop.
            bool periodic {};
            int64 n_times {};
            int64 n_out_times {};
        };

        Space space {};
        Frequency frequency {};
    };

    // Stable part of the atmosphere: everything the profile resolution needs.
    // It reads only [Z0], [RICH_NO] and [Latitude], all optional with a defined
    // default.
    struct MetSpec
    {
        real_t z0 {};
        real_t rich_no {};
        real_t zeta {};
        real_t psi_m {};
        // [Latitude] is a writer header value as well as the Coriolis parameter
        // input for the smooth-model mixing-layer depth, so it is resolved here
        // for every model rather than only on the smooth-model flux path.
        real_t latitude {};
    };

    // Flux part (L3): it needs the profile reference state, so it is resolved
    // after the profile is evaluated, never from [URef]/[RefHt] in L1.
    struct MetFluxSpec
    {
        real_t ustar {};
        real_t zi {};
        real_t mo_length {};
    };

    // Reynolds-stress scaling targets for the smooth-based models.  The resolver
    // evaluates the model formulas but never draws: each component keeps the
    // unsigned amplitude of the value left at "DEFAULT", and the conditioning
    // step draws the model's sign at the original position in the random stream.
    // An explicit [PC_UW]/[PC_UV]/[PC_VW] number replaces the value verbatim, while "NONE"
    // zeroes the component and skips it.
    struct ReynoldsSpec
    {
        struct Component
        {
            real_t magnitude {};
            bool skip {};
            // True only for a value left at "DEFAULT": the model-specific sign
            // formula still applies to `magnitude`.  An explicit number or
            // "NONE" is final and is used as-is.
            bool from_default {};
        };

        Component uw {};
        Component uv {};
        Component vw {};
    };

    struct IecSpec
    {
        IecStandard standard {};
        int velocity_class {};
        IECTurbClass turb_class {};
        IECWindType wind_type {};
        real_t etm_c {};
        // A numeric [IECturbc] is a turbulence intensity in percent:
        // sigma_1 = turbulence_intensity_frac * u_hub.  Empty means "evaluate the
        // IEC class formula"; `turb_class` is only meaningful in that case.
        std::optional<real_t> turbulence_intensity_frac {};
    };

    // Wind profile in its resolved form: which model to build and the reference
    // state its constructor consumes.  For a USR profile z_ref falls back to the
    // hub height when [RefHt] is omitted and u_ref is interpolated from the loaded
    // user table; for the IECKAI extreme-wind models the power law is built from
    // (HubHt, UHub) instead of (RefHt, URef).  pl_exp is only meaningful for the
    // PL and IEC models.
    struct ProfileSpec
    {
        ProfileModel model {};
        real_t ref_ht {};
        real_t u_ref {};
        real_t pl_exp {};
        real_t z0 {};
        real_t psi_m {};
        real_t h_ang {};
        real_t v_ang {};
        // USR profile shape; only meaningful when model == usr.  The table data
        // itself stays in UserData.
        int64 usr_num_z {};
        std::array<real_t, wind_comps> usr_std_scale {1.0_r, 1.0_r, 1.0_r};
    };

    // Values that only the evaluated profile can produce.  The composition root
    // builds this once, after the profile has been evaluated, so it is immutable
    // from construction.  u_hub is deliberately not stored here: it stays the
    // single hub-height value owned by the composition root.
    struct ProfileEvalSpec
    {
        // Profile speed at 10 m.
        real_t u10 {};
        // TurbSim's equivalent power-law exponent for non-PL/IEC profiles:
        // ln(u_top/u_hub) / ln(z_top/z_hub).
        real_t pl_exp_equiv {};
    };

    // User-defined PSD table shape and scaling.  Only the USRINP model reads
    // [NumUSRf] and [SpecScale1/2/3]; the table itself stays in UserData.
    struct UserSpectraSpec
    {
        int64 num_usr_f {};
        std::array<real_t, wind_comps> scale {1.0_r, 1.0_r, 1.0_r};
    };

    // Per-component coherence types and the decrement/offset pairs the CPSD
    // kernel consumes, already including the SCMod/InCDec overrides.
    struct CoherenceSpec
    {
        std::array<CohModel, wind_comps> coh_types {};
        std::array<real_t, wind_comps> decrements {};
        std::array<real_t, wind_comps> offsets {};
        real_t coh_exp {};
    };

    // Mann tensor parameters.  Only the Mann model reads them; ae/LScale/Gamma are
    // required by its validator and the rest carry defaults.
    struct TensorSpec
    {
        real_t ae {};
        real_t l_scale {};
        real_t gamma {};
        real_t sinc_thres {};
        bool aperiodic_x {};
        bool aperiodic_y {};
        bool aperiodic_z {};
    };

    struct ScalingSpec
    {
        int64 scale_iec {};
    };

    // Writer requests taken from the deck, not the final file set: the tower
    // request can produce a .twr or a .bts depending on the other switches, and
    // the formatted and HAWC2 requests expand to several files.  That derivation
    // stays with the output manager.
    struct OutputSpec
    {
        bool hub_turb_bin {};
        bool hub_turb_dat {};
        bool aerodyn_hh {};
        bool turbsim_bts {};
        bool bladed_wnd {};
        bool tower {};
        bool hawc2 {};
        bool formatted_uvw {};
    };

    struct SolverSpec
    {
        bool sparse_llt {};
        unsigned int parallelism {};
        real_t sparse_tol {};
        real_t sparse_density {};
    };

    struct RngSpec
    {
        std::uint64_t seed {};
        RngType rng_type {};
        bool ts_compat {};
        bool exact_gaussian {};
    };
}

#endif // VENTUSGEN_RESOLVER_SPECS_H
