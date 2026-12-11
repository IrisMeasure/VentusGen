// The IEC von Karman model
// For more information, see IEC 61400-1: 1999 Annex B

#ifndef VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H
#define VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H

#include "../../core/aliases.h"

namespace ventusgen::cpsd {

    struct IecvkmSpectrum
    {
        std::array<real_t, wind_comps> sigma{};
        real_t integral_scale{};
        real_t u_hub{};

        // IEC 61400-1: 1999 Eqs. (B.4) and (B.5)
        real_t operator()(const real_t f, const int k) const
        {
            const real_t s = sigma[k];
            const real_t l = integral_scale;
            const real_t l_over_v = l / u_hub;
            const real_t normed_f = f * l_over_v;
            const real_t normed_f_sq = normed_f * normed_f;
            const real_t temp = 1 + 71.0_r * normed_f_sq;
            real_t psd_over_f;
            if (k == 0) {
                psd_over_f = 4.0_r * l_over_v * pow_comp<-5, 6>(temp);
            } else {
                psd_over_f = 2.0_r * l_over_v * (1.0_r + 189.0_r * normed_f_sq) * pow_comp<-11, 6>(temp);
            }
            return psd_over_f * s * s;
        }

        void operator()(const real_t f, const int k, VectorXr& out) const { out.setConstant((*this)(f, k)); }

        void operator()(const VectorXr& fs, const int k, Eigen::Ref<MatrixXr> out) const {
            for (Eigen::Index i = 0; i < fs.size(); ++i) {
                out.col(i).setConstant((*this)(fs[i], k));
            }
        }
    };

    inline IecvkmSpectrum make_iecvkm_spectrum(const InputParameters& inputs, const profile::Profile& prof)
    {
        const auto& model = inputs.turbine_model_specifications;
        const auto& met = inputs.meteorological_boundary_conditions;

        const IecStandard standard = get_iec_standard(inputs);
        const auto z_hub = utils::as_real(model.hub_ht);
        const real_t u_hub = prof(z_hub);

        // IEC 61400-1: 1999 Eq. (B.5)
        real_t sigma_1;
        if (const auto turb_c_res = utils::as_real_opt(met.iec_turb_c))
            sigma_1 = turb_c_res.value() / 100.0_r * u_hub;
        else {
            const real_t etm_c = utils::as_real_opt(met.etm_c).value_or(runtime::default_etm_c);
            const auto turb_c_str = utils::as_string(met.iec_turb_c, utils::TextCase::lower);
            const IECTurbClass turb_class = get_iec_turb_class(turb_c_str);
            // todo: Use 0 for unused to make nvcc happy
            sigma_1 = cal_iec_sigma_1(standard, 0, turb_class, IECWindType::ntm, u_hub, etm_c);
        }

        const real_t hub_ht = utils::as_real(model.hub_ht);
        const real_t lambda_1 = std::min(0.7_r * hub_ht, 21.0_r);
        const real_t integral_scale = 3.5_r * lambda_1;

        return IecvkmSpectrum{.sigma = {sigma_1, sigma_1, sigma_1}, .integral_scale = integral_scale, .u_hub = u_hub};
    }

}

#endif // VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H
