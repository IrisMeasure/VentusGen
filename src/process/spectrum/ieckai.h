// The IEC Kaimal model
// For more information, see IEC 61400-1: 2019 Annex C

#ifndef VENTUSGEN_PROCESS_SPECTRUM_IECKAI_H
#define VENTUSGEN_PROCESS_SPECTRUM_IECKAI_H

#include "base.h"
#include "../iec_common.h"
#include "../../core/aliases.h"

namespace ventusgen::cpsd {
    struct IeckaiSpectrum
    {
        std::array<real_t, wind_comps> sigma {};
        std::array<real_t, wind_comps> integral_scale {};
        real_t u_hub {};

        // IEC 61400-1: 2019 Eq. (C.14)
        real_t operator()(const real_t f, const int k) const {
            const real_t sk = sigma[k];
            const real_t lk = integral_scale[k];
            const real_t normed_f = f * lk / u_hub;
            const real_t normed_psd = (4.0_r * lk / u_hub) / pow_comp<5, 3>(1.0_r + 6.0_r * normed_f);
            return normed_psd * sk * sk;
        }

        void operator()(const real_t f, const int k, VectorXr &out) const {
            out.setConstant((*this)(f, k));
        }

        void operator()(const VectorXr& fs, const int k, Eigen::Ref<MatrixXr> out) const {
            for (Eigen::Index i = 0; i < fs.size(); ++i) {
                out.col(i).setConstant((*this)(fs[i], k));
            }
        }
    };

    inline IeckaiSpectrum make_ieckai_spectrum(const InputParameters& inputs, const profile::Profile& prof)
    {
        const auto& model = inputs.turbine_model_specifications;
        const auto& met = inputs.meteorological_boundary_conditions;

        const auto z_hub = utils::as_real(model.hub_ht);

        const IecStandard standard = get_iec_standard(inputs);
        const auto [velocity_class, wind_type] = get_iec_wind(inputs);

        const real_t u_hub = prof(z_hub);

        // IEC 61400-1: 2019 Table C.1
        real_t sigma_1;
        if (const auto turb_c_opt = utils::as_real_opt(met.iec_turb_c))
            sigma_1 = turb_c_opt.value() / 100.0_r * u_hub;
        else {
            const real_t etm_c = utils::as_real_opt(met.etm_c).value_or(runtime::default_etm_c);
            const auto turb_c_str = utils::as_string(met.iec_turb_c, utils::TextCase::lower);
            const IECTurbClass turb_class = get_iec_turb_class(turb_c_str);
            sigma_1 = cal_iec_sigma_1(standard, velocity_class, turb_class, wind_type, u_hub, etm_c);
        }
        const real_t sigma_2 = 0.8_r * sigma_1;
        const real_t sigma_3 = 0.5_r * sigma_1;

        // IEC 61400-1: 2019 Table C.1
        real_t lambda_1;
        if (standard == IecStandard::std1_ed2 || standard == IecStandard::std2_ed3) { lambda_1 = std::min(0.7_r * z_hub, 21.0_r); }
        else { lambda_1 = std::min(0.7_r * z_hub, 42.0_r); }

        const real_t integral_scale_1 = 8.1_r * lambda_1;
        const real_t integral_scale_2 = 2.7_r * lambda_1;
        const real_t integral_scale_3 = 0.66_r * lambda_1;

        return IeckaiSpectrum{
            .sigma = {sigma_1, sigma_2, sigma_3},
            .integral_scale = {integral_scale_1, integral_scale_2, integral_scale_3},
            .u_hub = u_hub
        };
    }
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_IECKAI_H
