// Functors for turbulence spectra.
// All spectra are divided into two categories: uniform spectra and height‑dependent spectra.
//
// Functor for an uniform spectrum provides (concept <UniformSpectrumFunctor>):
//     operator(real_t f, int k) for a point,
//     operator(real_t f, int k, VectorXr &out) for a vector with same frequency, and
//     operator(const VectorXr& fs, int k, Eigen::Ref<MatrixXr> out) for a matrix with different frequencies.
//
// Functor for a height dependent spectrum provides (concept <HeightDependentSpectrumFunctor>):
//     operator(real_t f, real_t z, real_t u, int k) for a point,
//     operator(real_t f, const VectorXr &zs, const VectorXr &us, int k, VectorXr &out) for a vector with same frequency, and
//     operator(const VectorXr& fs, const VectorXr &zs, const VectorXr &us, int k, Eigen::Ref<MatrixXr> out) for a matrix with different frequencies.
//
// todo: the operator() for matrix is not yet constrained by the concepts.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_SPECTRUM_H
#define VENTUSGEN_PROCESS_SPECTRUM_SPECTRUM_H

#include <optional>

#include "api.h"
#include "ieckai.h"
#include "iecvkm.h"
#include "none.h"
#include "nwtcup.h"
#include "smooth.h"
#include "usrinp.h"
#include "wf_dw.h"
#include "wf_upw.h"
#ifdef USE_EXPR
#include "expr.h"
#endif
#include "../../core/concepts.h"
#include "../../io/input/user_data.h"

namespace ventusgen::cpsd {
    template <HeightDependentSpectrumFunctor Spectrum>
    Spectrum make_smooth_based_spectrum(const resolver::MetSpec& met, const resolver::MetFluxSpec& flux)
    {
        // The stability and flux numbers are resolved in the resolver with the
        // same formulas the factory used to apply here.
        return {met.zeta, flux.ustar, flux.mo_length, flux.zi};
    }

    template <typename Executor>
    auto dispatch_spectrum_execution(
        const resolver::ModelSpec& model,
        const std::optional<resolver::IecSpec>& iec,
        const resolver::MetSpec& met,
        const std::optional<resolver::MetFluxSpec>& met_flux,
        const resolver::ProfileEvalSpec& profile_eval,
        const resolver::GridSpec::Space& space,
        const std::optional<resolver::UserSpectraSpec>& user_spectra,
        const UserData& user_data,
        const real_t u_hub,
        Executor&& exec)
    {
        switch (model.turb_model) {
        case TurbModel::ieckai:
            return exec(make_ieckai_spectrum(iec.value(), u_hub, space));
        case TurbModel::iecvkm:
            return exec(make_iecvkm_spectrum(iec.value(), u_hub, space));
        case TurbModel::api:
            return exec(make_api_spectrum(iec.value(), u_hub, profile_eval.u10, space));
        case TurbModel::smooth:
            return exec(make_smooth_based_spectrum<SmoothSpectrum>(met, met_flux.value()));
        case TurbModel::nwtcup:
            return exec(make_smooth_based_spectrum<NwtcupSpectrum>(met, met_flux.value()));
        case TurbModel::wf_upw:
            return exec(make_smooth_based_spectrum<WfupwSpectrum>(met, met_flux.value()));
        case TurbModel::wf_07d:
        case TurbModel::wf_14d:
            return exec(make_smooth_based_spectrum<WfdwSpectrum>(met, met_flux.value()));
        case TurbModel::usrinp:
            return exec(make_usrinp_spectrum(user_spectra.value(), user_data));
#ifdef USE_EXPR
        case TurbModel::uexpr:
            return exec(UexprSpectrum{user_data.expr});
        case TurbModel::hdexpr:
            return exec(HdexprSpectrum{user_data.expr});
#endif
        case TurbModel::none:
        default:
            // todo: A placeholder. Some of spectra has not been implemented.
            return exec(NoneSpectrum{});
        }
    }
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_SPECTRUM_H
