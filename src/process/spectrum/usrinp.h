//
// User-defined input spectrum support for the CPSD process.
// Defines UsrinpSpectrum and make_usrinp_spectrum.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_USRINP_H
#define VENTUSGEN_PROCESS_SPECTRUM_USRINP_H

#include "../../core/aliases.h"
#include "../../math/interpolation.h"

namespace ventusgen::cpsd {
    struct UsrinpSpectrum {
        VectorXr freqs {};
        std::array<VectorXr, wind_comps> spec {};

        UsrinpSpectrum(VectorXr&& freqs, VectorXr&& spec_u, VectorXr&& spec_v, VectorXr&& spec_w):
        freqs(std::move(freqs))
        {
            spec[u_comp] = std::move(spec_u);
            spec[v_comp] = std::move(spec_v);
            spec[w_comp] = std::move(spec_w);
        }

        real_t operator()(const real_t f, const int k) const {
            return math::interpolation::linear_interpolate(f, freqs, spec[k]);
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

    inline UsrinpSpectrum make_usrinp_spectrum(const InputParameters& inputs, const UserData& user_data)
    {
        const auto & [num_usr_f, spec_scale1, spec_scale2, spec_scale3] = inputs.user_defined_spectra;
        const auto &df = user_data.model_df;

        const auto n_user_freq = utils::as_int(num_usr_f);
        const auto scale_u = utils::as_real(spec_scale1);
        const auto scale_v = utils::as_real(spec_scale2);
        const auto scale_w = utils::as_real(spec_scale3);

        // TurbSim reads exactly NumUSRf rows and sorts them by frequency in
        // GetUSRSpec; ignore any extra rows and match that ordering here. This
        // also keeps negative frequencies usable as interpolation anchors.
        const auto sorted_df = df.resized(n_user_freq).sort_s(0);

        VectorXr user_freqs = Eigen::VectorXd::Map(sorted_df.col_s(0).data(), n_user_freq).cast<real_t>();
        VectorXr spec_u = Eigen::VectorXd::Map(sorted_df.col_s(1).data(), n_user_freq).cast<real_t>() * scale_u;
        VectorXr spec_v = Eigen::VectorXd::Map(sorted_df.col_s(2).data(), n_user_freq).cast<real_t>() * scale_v;
        VectorXr spec_w = Eigen::VectorXd::Map(sorted_df.col_s(3).data(), n_user_freq).cast<real_t>() * scale_w;

        return {std::move(user_freqs), std::move(spec_u), std::move(spec_v), std::move(spec_w)};
    }
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_USRINP_H
