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
#include "../spec_related.h"
#include "../../core/concepts.h"
#include "../../io/input/input_parameters.h"

namespace ventusgen::cpsd {
    template <HeightDependentSpectrumFunctor SpecFunctor>
    SpecFunctor make_smooth_based_spectrum(const InputParameters& inputs, const profile::Profile& prof, const TurbModel turb_model)
    {
        const auto& model = inputs.turbine_model_specifications;
        const auto& met = inputs.meteorological_boundary_conditions;
        const auto& non_iec_met = inputs.non_iec_meteorological_boundary_conditions;

        const real_t u_ref = prof.u_ref;
        const real_t z_ref = prof.z_ref;

        real_t rich_no = utils::as_real(non_iec_met.rich_no);
        if (turb_model == TurbModel::nwtcup) { rich_no = std::clamp(rich_no, -1.0_r, 1.0_r); }

        const real_t z0 = utils::as_real_opt(met.z0).value_or(get_default_z0(turb_model));
        const real_t zeta = cal_zeta_stability(turb_model, rich_no);

        // >= neutral
        const real_t ustar_diab = cal_ustar_diab(u_ref, z_ref, z0, zeta);
        const real_t default_ustar = cal_ustar(turb_model, ustar_diab, zeta);
        const real_t ustar = utils::as_real_opt(non_iec_met.u_star).value_or(default_ustar);

        // < neutral
        const real_t z_hub = utils::as_real(model.hub_ht);
        const real_t latitude = utils::as_real_opt(non_iec_met.latitude).value_or(runtime::default_latitude);
        const real_t mo_length = cal_mo_length(zeta, z_hub);
        const real_t fc = cal_coriolis_param(latitude);
        const real_t default_zi = cal_mixing_layer_depth(ustar, ustar_diab, u_ref, z_ref, z0, fc);
        const real_t zi = utils::as_real_opt(non_iec_met.zi).value_or(default_zi);

        return {zeta, ustar, mo_length, zi};
    }

    template <typename Executor>
    auto dispatch_spectrum_execution(
        const InputParameters& input_params,
        const profile::Profile& profile,
        const UserData& user_data,
        Executor&& exec)
    {
        switch (const auto turb_model = get_turb_model(input_params)) {
        case TurbModel::ieckai:
            return exec(make_ieckai_spectrum(input_params, profile));
        case TurbModel::iecvkm:
            return exec(make_iecvkm_spectrum(input_params, profile));
        case TurbModel::api:
            return exec(make_api_spectrum(input_params, profile));
        case TurbModel::smooth:
            return exec(make_smooth_based_spectrum<SmoothSpectrum>(input_params, profile, turb_model));
        case TurbModel::nwtcup:
            return exec(make_smooth_based_spectrum<NwtcupSpectrum>(input_params, profile, turb_model));
        case TurbModel::wf_upw:
            return exec(make_smooth_based_spectrum<WfupwSpectrum>(input_params, profile, turb_model));
        case TurbModel::wf_07d:
        case TurbModel::wf_14d:
            return exec(make_smooth_based_spectrum<WfdwSpectrum>(input_params, profile, turb_model));
        case TurbModel::usrinp:
            return exec(make_usrinp_spectrum(input_params, user_data));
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
