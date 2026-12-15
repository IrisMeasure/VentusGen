//
// API spectrum definition providing ApiSpectrum and make_api_spectrum for turbulence spectrum processing.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_API_H
#define VENTUSGEN_PROCESS_SPECTRUM_API_H

#include "ieckai.h"

namespace ventusgen::cpsd {

    struct ApiSpectrum
    {
        real_t uz10{};
        IeckaiSpectrum ieckai_spectrum{};
        real_t u1{};
        real_t coeff_temp {};

        static constexpr real_t n = 0.468_r;
        static constexpr real_t exp_outer = 5.0_r / (3.0_r * n);

        ApiSpectrum(const real_t uz10, const IeckaiSpectrum &spectrum): uz10(uz10), ieckai_spectrum(spectrum), u1(uz10 / 10.0_r),
        coeff_temp(320.0_r * u1 * u1) {}

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k) const
        {
            if (k == u_comp) {
                const real_t z1 = z / 10.0_r;
                const real_t f_tilde = 172.0_r * pow_comp<-3, 4>(u1) * f * pow_comp<2, 3>(z1);
                const real_t temp0 = 320.0_r * u1 * u1 * std::pow(z1, 0.45_r);
                return temp0 / std::pow(1.0_r + std::pow(f_tilde, n), exp_outer);
            }
            return ieckai_spectrum(f, k);
        }

        void operator()(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out) const
        {
            if (k == u_comp) {
                const ArrayXr z1 = (zs / 10.0_r).array();
                const ArrayXr f_tilde = 172.0_r * pow_comp<-3, 4>(u1) * f * pow_2_3(z1).array();
                const ArrayXr temp0 = 320.0_r * u1 * u1 * z1.pow(0.45_r);
                out = (temp0 / (1.0_r + f_tilde.pow(n)).pow(exp_outer)).matrix();
            }
            else {
                ieckai_spectrum(f, k, out);
            }
        }

        void operator()(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out) const
        {
            eigen_assert(zs.size() == us.size());
            eigen_assert(fs.size() == out.cols());
            eigen_assert(zs.size() == out.rows());

            if (k == u_comp) {
                const ArrayXr z1 = (zs / 10.0_r).array();
                const VectorXr f_tilde_z = 172.0_r * pow_comp<-3, 4>(u1) * pow_2_3(z1);
                const ArrayXr temp0 = 320.0_r * u1 * u1 * z1.pow(0.45_r);
                const MatrixXr f_tilde_mat = f_tilde_z * fs.transpose();
                out = temp0.matrix().asDiagonal() * (1.0_r + f_tilde_mat.array().pow(n)).pow(-exp_outer).matrix();
            }
            else {
                VectorXr temp_out(zs.size());
                for (Eigen::Index i = 0; i < fs.size(); ++i) {
                    (*this)(fs[i], zs, us, k, temp_out);
                    out.col(i) = temp_out;
                }
            }
        }
    };

    inline ApiSpectrum make_api_spectrum(const resolver::IecSpec& iec, const real_t u_hub,
                                         const real_t u10, const resolver::GridSpec::Space& space)
    {
        // todo: the API v and w components use Ieckai, so validation checks that apply to Ieckai should also apply to API!
        return {u10, make_ieckai_spectrum(iec, u_hub, space)};
    }
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_API_H
