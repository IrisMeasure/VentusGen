//
// ResolvedCase: the composition of the resolved input specs for one run.
//
// The composition root owns it; no computation function takes it.  All members
// are plain data produced by the resolve_* functions, except the two fields at
// the end that need the evaluated profile and are therefore filled by the
// composition root.

#ifndef VENTUSGEN_RESOLVER_RESOLVED_CASE_H
#define VENTUSGEN_RESOLVER_RESOLVED_CASE_H

#include <optional>

#include "../core/aliases.h"
#include "specs.h"

namespace ventusgen::resolver {
    struct ResolvedCase
    {
        ModelSpec model {};
        GridSpec grid {};
        MetSpec met {};
        // Only the IEC-family models (IECKAI, IECVKM, API) have an IEC
        // classification; for every other model no IEC key is read and this is
        // empty.
        std::optional<IecSpec> iec {};
        ProfileSpec profile {};
        // Only the USRINP model reads [NumUSRf]/[SpecScale1/2/3]; the table data
        // itself stays in UserData.
        std::optional<UserSpectraSpec> user_spectra {};
        // Filled only for the Mann model; default-initialized otherwise.
        TensorSpec tensor {};
        ScalingSpec scaling {};
        OutputSpec output {};
        SolverSpec solver {};
        RngSpec rng {};

        // Filled by the composition root, never by resolve_case():
        // - grid.frequency needs u_hub, so it is resolved after the profile is
        //   evaluated;
        // - u_hub is the profile evaluated at the hub height;
        // - met_flux needs the profile reference state (u_ref, z_ref), so it is
        //   resolved after the profile has been evaluated; it exists only for the
        //   models that consume the surface flux (the smooth-based spectra and
        //   their Reynolds-stress scaling), and stays empty for the others;
        // - reynolds needs u_hub, the profile shear and the resolved met flux, so
        //   it is built after those; it exists only for the smooth-based models.
        real_t u_hub {};
        std::optional<MetFluxSpec> met_flux {};
        std::optional<ReynoldsSpec> reynolds {};
    };
}

#endif // VENTUSGEN_RESOLVER_RESOLVED_CASE_H
