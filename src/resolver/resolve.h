//
// Resolver entry points: every function takes only the input tables it consumes
// and returns one POD spec.  The layer is pure: no random numbers, no file I/O,
// no clock, no globals; the same inputs always produce the same spec.
//
// The composition of these specs (ResolvedCase, the `.sum` view) is built by
// resolve_case(); it is not a container for computation.

#ifndef VENTUSGEN_RESOLVER_RESOLVE_H
#define VENTUSGEN_RESOLVER_RESOLVE_H

#include "../core/aliases.h"
#include "../io/input/input_parameters.h"
#include "../result/result.h"
#include "iec.h"
#include "resolved_case.h"
#include "specs.h"

namespace ventusgen::resolver {
    // Precondition: [TurbModel] is present and valid (input validation).
    ModelSpec resolve_model(const Met& met);

    // Grid geometry.  Reads [HubHt], [GridHeight], [GridWidth], [NumGrid_Y],
    // [NumGrid_Z] and [WrADTWR]; all are guaranteed by input validation (or, for
    // WrADTWR, carry a default).  The frequency fields are not part of this step.
    GridSpec resolve_grid(const TurbineSpec& turbine, const Runtime& runtime_options);

    // Time axis.  Needs u_hub because the non-periodic output window is extended
    // by one flow pass over the grid, which is why this part of GridSpec is
    // resolved after the profile has been evaluated.
    GridSpec::Frequency resolve_frequency(const TurbineSpec& turbine, const GridSpec::Space& space,
                                          real_t u_hub);

    // L1: stable atmosphere.  Reads only [Z0], [RICH_NO] and [Latitude] (all
    // optional with a defined default); it never reads [URef] or [RefHt].
    MetSpec resolve_met(const Met& met, const NonIecMet& non_iec, ModelSpec model);

    // L3: flux, after the profile has been evaluated.  `u_ref`/`z_ref` come from
    // the profile (for USR they are table-interpolated, not input keys) and
    // `z_hub` from [HubHt]; this function reads only [UStar] and [ZI].
    MetFluxSpec resolve_met_flux(const NonIecMet& non_iec, const MetSpec& met_spec, ModelSpec model,
                                 real_t u_ref, real_t z_ref, real_t z_hub);

    // Reynolds-stress scaling amplitudes for the smooth-based models (NWTCUP,
    // SMOOTH, WF_UPW, WF_07D, WF_14D, USRINP).  Reads [PC_UW]/[PC_UV]/[PC_VW]
    // only: a number is used verbatim, "NONE" skips the component, and anything
    // else keeps the model default.  `u_hub` is the evaluated profile speed and
    // `shear` the mean-profile slope over the grid, both passed by the
    // composition root.  No random numbers are drawn here; the signs stay in the
    // conditioning step at their original position in the random stream.
    ReynoldsSpec resolve_reynolds(const NonIecMet& non_iec, const MetSpec& met_spec,
                                  const MetFluxSpec& met_flux, ModelSpec model,
                                  const GridSpec::Space& space, real_t u_hub, real_t shear);

    // Only for the IEC-family models (IECKAI, IECVKM, API): their validator
    // guarantees [IECstandard] and [IEC_WindType].  [IECturbc] may be absent for
    // the EWM family, so it is read tolerantly; [ETMc] defaults to 2.0.
    IecSpec resolve_iec(const Met& met);

    // L2: profile.  Model selection (including the IECKAI extreme-wind override
    // that forces the power law) and the reference point.  [RefHt]/[URef] are read
    // only where input validation guarantees them: a USR profile falls back to
    // HubHt and interpolates u_ref from the loaded user table, and the IECKAI xEWM
    // family uses the fixed hub speed instead.  [PLExp] is optional; when it is
    // defaulted the IEC wind type is needed for the PL/IEC profiles, so that key
    // is read tolerantly (missing => NTM) and only on those branches.
    ProfileSpec resolve_profile(const TurbineSpec& turbine, const Met& met, ModelSpec model,
                                const MetSpec& met_spec, const std::optional<IecSpec>& iec,
                                const UserProfile& user_profile, const UserData& user_data,
                                real_t z_hub);

    // Per-component coherence models and decrement/offset pairs, including the
    // [SCMod1/2/3], [InCDec1/2/3] and [CohExp] overrides.  The IEC standard is
    // taken from the IecSpec (IEC-family models only; for the others the
    // model-specific defaults do not depend on it), the hub height from the
    // resolved grid space, and the reference speed from the evaluated profile.
    CoherenceSpec resolve_coherence(const SpatialCoherence& coherence, ModelSpec model,
                                    const std::optional<IecSpec>& iec, const MetSpec& met,
                                    const GridSpec::Space& space, real_t u_hub);

    // Only for [TurbModel] == "USRINP": its validator requires [NumUSRf] and the
    // [SpecScale1/2/3] defaults are defined.  The table data stays in UserData.
    UserSpectraSpec resolve_user_spectra(const UserSpectra& spectra);

    // Only for [TurbModel] == "MANN": its validator guarantees [ae], [LScale] and
    // [Gamma]; the remaining keys carry defaults.
    TensorSpec resolve_tensor(const MannParameters& mann);

    ScalingSpec resolve_scaling(const Runtime& runtime_options);

    OutputSpec resolve_output(const Runtime& runtime_options);

    // Composition root.  Only the IEC-family models get an IecSpec and only the
    // Mann model gets a TensorSpec.  u_hub and the met flux need the evaluated
    // profile, so the caller fills them after building the profile.
    Result<ResolvedCase> resolve_case(const InputParameters& inputs, const UserData& user_data,
                                      StatusAggregator& status);

    SolverSpec resolve_solver(const VentusOptions& options);

    RngSpec resolve_rng(const Runtime& runtime, const VentusOptions& options);

    // TurbSim's equivalent power-law exponent for non-PL/IEC profiles:
    // ln(u_top/u_hub) / ln(z_top/z_hub); 0 when a ratio is not positive.
    real_t cal_pl_exp_equiv(real_t u_hub, real_t u_top, real_t z_hub, real_t z_top) noexcept;
}

#endif // VENTUSGEN_RESOLVER_RESOLVE_H
