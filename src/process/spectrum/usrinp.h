//
// User-defined input spectrum support for the CPSD process.
// Defines UsrinpSpectrum and make_usrinp_spectrum.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_USRINP_H
#define VENTUSGEN_PROCESS_SPECTRUM_USRINP_H

#include "../../core/aliases.h"
#include "../../io/input/user_data.h"
#include "../../math/interpolation.h"
#include "../../resolver/specs.h"

namespace ventusgen::cpsd {
    struct UsrinpSpectrum {
        VectorXr freqs {};
        std::array<VectorXr, wind_comps> spectrum {};

        UsrinpSpectrum(VectorXr&& freqs, VectorXr&& spectrum_u, VectorXr&& spectrum_v, VectorXr&& spectrum_w):
        freqs(std::move(freqs))
        {
            spectrum[u_comp] = std::move(spectrum_u);
            spectrum[v_comp] = std::move(spectrum_v);
            spectrum[w_comp] = std::move(spectrum_w);
        }

        real_t operator()(const real_t f, const int k) const {
            return math::interpolation::linear_interpolate(f, freqs, spectrum[k]);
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

    inline UsrinpSpectrum make_usrinp_spectrum(const resolver::UserSpectraSpec& spectra, const UserData& user_data)
    {
        const auto &df = user_data.model_df;

        const auto n_user_freq = spectra.num_usr_f;
        const auto scale_u = spectra.scale[u_comp];
        const auto scale_v = spectra.scale[v_comp];
        const auto scale_w = spectra.scale[w_comp];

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
