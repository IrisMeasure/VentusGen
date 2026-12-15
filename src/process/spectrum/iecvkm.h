// The IEC von Karman model
// For more information, see IEC 61400-1: 1999 Annex B

#ifndef VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H
#define VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H

#include "base.h"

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

    inline IecvkmSpectrum make_iecvkm_spectrum(const resolver::IecSpec& iec, const real_t u_hub,
                                               const resolver::GridSpec::Space& space)
    {
        // IEC 61400-1: 1999 Eq. (B.5)
        // A numeric [IECturbc] is a turbulence intensity; otherwise the 1999
        // standard's formula takes neither a wind type nor a velocity class, so
        // the historical (0, NTM) arguments are kept.
        const real_t sigma_1 = iec.turbulence_intensity_frac
            ? *iec.turbulence_intensity_frac * u_hub
            : resolver::cal_iec_sigma_1(iec.standard, 0, iec.turb_class, IECWindType::ntm,
                                        u_hub, iec.etm_c);

        const real_t lambda_1 = std::min(0.7_r * space.z_hub, 21.0_r);
        const real_t integral_scale = 3.5_r * lambda_1;

        return IecvkmSpectrum{.sigma = {sigma_1, sigma_1, sigma_1}, .integral_scale = integral_scale, .u_hub = u_hub};
    }

}

#endif // VENTUSGEN_PROCESS_SPECTRUM_IECVKM_H
