// The Risø smooth-terrain model
// The empirical coefficients are obtained directly from the original TurbSim.
// Also refers to:
// [1] Højstrup, J. “Velocity Spectra in the Unstable Planetary Boundary Layer.”
// Journal of the Atmospheric Sciences, Vol. 39, October 1982; pp. 2239-2248.
// [2] Olesen, H.R.; Larsen, S.E.; Højstrup, J. “Modeling Velocity Spectra in the Lower Part of the Planetary Boundary Layer.”
// Boundary-Layer Meteorology, Vol. 29, July 1984; pp. 285-312.
//
// The struct `SmoothSpectrum` is composed into structs for NWTCUP, WF_07D, WF_14D, WF_UPW, and GP_LLJ.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_SMOOTH_H
#define VENTUSGEN_PROCESS_SPECTRUM_SMOOTH_H

#include <array>

#include "base.h"

namespace ventusgen::cpsd {
    struct SmoothSpectrum
    {

        real_t zeta{};
        real_t ustar{};
        real_t ustar_sq{};

        real_t phi_m{};
        real_t temp_phi{};

        real_t mo_length{};
        real_t zi{};
        real_t zil{};

        real_t kolmogorov_exp = 5.0_r / 3.0_r;

        std::array<real_t, wind_comps> s1_vals{79.0_r, 13.0_r, 3.5_r};
        std::array<real_t, wind_comps> s2_vals{263.0_r, 32.0_r, 8.6_r};

        enum class SpecComp: int
        {
            both = 0,
            low = 1,
            high = 2,
        };

        SmoothSpectrum(const real_t zeta, const real_t ustar, const real_t mo_length, const real_t zi) :
            zeta(zeta), ustar(ustar), ustar_sq(ustar * ustar), mo_length(mo_length), zi(zi)
        {
            if (zeta >= 0) {
                phi_m = 1.0_r + 4.7_r * zeta;
                const real_t phi_e = pow_comp<3, 2>(1.0_r + 2.5_r * std::pow(zeta, 0.6_r));
                temp_phi = ustar_sq * pow_comp<2, 3>(phi_e / phi_m);
                zil = std::cbrt((zi / mo_length) * (zi / mo_length));
            }
            else { zil = std::cbrt((zi / mo_length) * (zi / mo_length)); }
        }

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k,
                          const real_t scale = 1.0_r, const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            if (zeta >= 0) {
                const real_t temp_f = z / (u * phi_m);
                const real_t reduced_freq = f * temp_f;
                const real_t norm_factor = temp_phi / f * reduced_freq;
                return norm_factor * s1_vals[k] / (1.0_r + s2_vals[k] * pow_comp<5, 3>(reduced_freq));
            }
            return cal_spec_lh(f, z, u, k, SpecComp::both, scale, z_zi_sq_multiplier);
        }

        [[nodiscard]] real_t cal_spec_lh(const real_t f, const real_t z, const real_t u, const int k,
                                         const SpecComp s_comp = SpecComp::both, const real_t scale = 1.0_r,
                                         const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            const real_t ustar_sq_over_f = ustar_sq / f;
            real_t result{};

            if (s_comp == SpecComp::both || s_comp == SpecComp::low) {
                const real_t zi_over_u = zi / u;
                const real_t fi = f * zi_over_u;
                if (k == u_comp) { result += (0.5_r * fi) / (1.0_r + 2.2_r * pow_comp<5, 3>(fi)) * zil * ustar_sq_over_f; }
                else if (k == v_comp) { result += (0.95_r * fi) / pow_comp<5, 3>(1.0_r + 2.0_r * fi) * zil * ustar_sq_over_f; }
                else if (k == w_comp) {
                    const real_t z_over_u = z / u;
                    const real_t reduced_freq_physical = f * scale * z_over_u;
                    const real_t reduced_freq_sq = reduced_freq_physical * reduced_freq_physical;

                    const real_t z_over_zi = z / zi;
                    const real_t scaled_z_zi_sq = z_zi_sq_multiplier * z_over_zi * z_over_zi;
                    const real_t hypot_fz = std::sqrt(reduced_freq_sq + scaled_z_zi_sq);
                    const real_t temp_l_coeff = hypot_fz / std::sqrt(reduced_freq_sq + 0.0225_r);
                    result += temp_l_coeff * (0.95_r * fi / pow_comp<5, 3>(1.0_r + 2.0_r * fi)) * zil * ustar_sq_over_f;
                }
            }

            if (s_comp == SpecComp::both || s_comp == SpecComp::high) {
                const real_t z_over_u = z / u;
                const real_t reduced_freq = f * z_over_u;
                const real_t z_over_zi = z / zi;
                const real_t one_minus_zzi = 1.0_r - z_over_zi;
                const real_t temp_z_zi2 = one_minus_zzi * one_minus_zzi;
                if (k == u_comp) {
                    const real_t u_den = 1.0_r + 15.0_r * z_over_zi;
                    const real_t fr = reduced_freq / u_den;
                    result += (105.0_r * fr) / pow_comp<5, 3>(1.0_r + 33.0_r * fr)
                        * temp_z_zi2 / pow_comp<2, 3>(u_den) * ustar_sq_over_f;
                }
                else if (k == v_comp) {
                    const real_t v_den = 1.0_r + 2.8_r * z_over_zi;
                    const real_t fr = reduced_freq / v_den;
                    result += (17.0_r * fr) / pow_comp<5, 3>(1.0_r + 9.5_r * fr)
                        * temp_z_zi2 / pow_comp<2, 3>(v_den) * ustar_sq_over_f;
                }
                else if (k == w_comp) {
                    result += 2.0_r * reduced_freq / (1.0_r + 5.3_r * pow_comp<5, 3>(reduced_freq))
                        * temp_z_zi2 * ustar_sq_over_f;
                }
            }
            return result;
        }

        void operator()(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out,
                        const real_t scale = 1.0_r, const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            eigen_assert(zs.size() == us.size());
            const auto z_arr = zs.array();
            const auto u_arr = us.array();
            if (zeta >= 0) {
                const auto temp_f = z_arr / (u_arr * phi_m);
                const auto reduced_freq = f * temp_f;
                const auto norm_factor = (temp_phi / f) * reduced_freq;
                out.array() = norm_factor * s1_vals[k] / (1.0_r + s2_vals[k] * reduced_freq.pow(kolmogorov_exp));
            }
            else { cal_spec_lh(f, zs, us, k, out, SpecComp::both, scale, z_zi_sq_multiplier); }
        }

        void cal_spec_lh(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out,
                         const SpecComp s_comp = SpecComp::both, const real_t scale = 1.0_r, const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            eigen_assert(zs.size() == us.size());

            out.setZero();
            const auto z_arr = zs.array();
            const auto u_arr = us.array();

            const auto z_over_zi = z_arr / zi;
            const auto temp_z_zi2 = (1.0_r - z_over_zi).square();
            const auto z_over_u = z_arr / u_arr;
            const auto zi_over_u = zi / u_arr;
            const auto fi = f * zi_over_u;
            const auto reduced_freq = f * z_over_u;
            const auto ustar_sq_over_f = ustar_sq / f;

            if (s_comp == SpecComp::both || s_comp == SpecComp::low) {
                if (k == u_comp) {
                    out.array() += (0.5_r * fi) / (1.0_r + 2.2_r * fi.pow(kolmogorov_exp))
                        * zil * ustar_sq_over_f;
                }
                else if (k == v_comp) {
                    out.array() += (0.95_r * fi) / (1.0_r + 2.0_r * fi).pow(kolmogorov_exp)
                        * zil * ustar_sq_over_f;
                }
                else if (k == w_comp) {
                    const auto reduced_freq_physical = f * scale * z_over_u;
                    const auto reduced_freq_sq = reduced_freq_physical.square();
                    const auto scaled_z_zi_sq = z_zi_sq_multiplier * z_over_zi.square();
                    const auto hypot_fz = (reduced_freq_sq + scaled_z_zi_sq).sqrt();
                    const auto temp_l_coeff = hypot_fz / (reduced_freq_sq + 0.0225_r).sqrt();
                    out.array() += temp_l_coeff
                        * (0.95_r * fi / (1.0_r + 2.0_r * fi).pow(kolmogorov_exp))
                        * zil * ustar_sq_over_f;
                }
            }

            if (s_comp == SpecComp::both || s_comp == SpecComp::high) {
                if (k == u_comp) {
                    const auto u_den = 1.0_r + 15.0_r * z_over_zi;
                    const auto fr = reduced_freq / u_den;
                    out.array() += (105.0_r * fr) / (1.0_r + 33.0_r * fr).pow(kolmogorov_exp)
                        * temp_z_zi2 / u_den.pow(2.0_r / 3.0_r)
                        * ustar_sq_over_f;
                }
                else if (k == v_comp) {
                    const auto v_den = 1.0_r + 2.8_r * z_over_zi;
                    const auto fr = reduced_freq / v_den;
                    out.array() += (17.0_r * fr) / (1.0_r + 9.5_r * fr).pow(kolmogorov_exp)
                        * temp_z_zi2 / v_den.pow(2.0_r / 3.0_r)
                        * ustar_sq_over_f;
                }
                else if (k == w_comp) {
                    out.array() += 2.0_r * reduced_freq
                        / (1.0_r + 5.3_r * reduced_freq.pow(kolmogorov_exp))
                        * temp_z_zi2 * ustar_sq_over_f;
                }
            }
        }

        void operator()(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out,
                        const real_t scale = 1.0_r, const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            eigen_assert(zs.size() == us.size());
            const Eigen::Index nz = zs.size();
            const Eigen::Index nf = fs.size();
            eigen_assert(out.rows() == nz && out.cols() == nf);

            if (zeta >= 0) {
                const ArrayXr temp_f = zs.array() / (us.array() * phi_m);
                const ArrayXr norm_factor = temp_phi * temp_f;
                const Eigen::Map<const RowVectorXr> fs_row(fs.data(), nf);
                const MatrixXr reduced_freq_mat = temp_f.matrix() * fs_row; // nz × nf
                out.array() = (norm_factor * s1_vals[k]) /
                              (1.0_r + s2_vals[k] * reduced_freq_mat.array().pow(kolmogorov_exp));
            } else {
                cal_spec_lh(fs, zs, us, k, out, SpecComp::both, scale, z_zi_sq_multiplier);
            }
        }

        void cal_spec_lh(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out,
                         const SpecComp s_comp = SpecComp::both, const real_t scale = 1.0_r, const real_t z_zi_sq_multiplier = 0.09_r) const
        {
            eigen_assert(zs.size() == us.size());
            const Eigen::Index nz = zs.size();
            const Eigen::Index nf = fs.size();
            eigen_assert(out.rows() == nz && out.cols() == nf);

            // Frequency as a row vector (zero-copy mapping)
            Eigen::Map<const RowVectorXr> fs_row(fs.data(), nf);

            out.setZero();

            // ===== Precomputed values that depend only on position (column vector) =====
            const ArrayXr z_over_zi = zs.array() / zi;
            const ArrayXr temp_z_zi2 = (1.0_r - z_over_zi).square();
            const ArrayXr z_over_u = zs.array() / us.array();
            const ArrayXr zi_over_u = zi / us.array();

            // ===== Precomputed values that depend only on frequency (row vector) =====
            const RowVectorXr ustar_sq_over_f_row = ustar_sq / fs.array();

            // ===== Matrices that depend on both frequency and position =====
            const MatrixXr fi_mat = zi_over_u.matrix() * fs_row; // nz × nf
            const MatrixXr reduced_freq_mat = z_over_u.matrix() * fs_row; // nz × nf

            // ---------- Low-frequency part ----------
            if (s_comp == SpecComp::both || s_comp == SpecComp::low) {
                if (k == u_comp) {
                    MatrixXr term = (0.5_r * fi_mat.array() /
                        (1.0_r + 2.2_r * fi_mat.array().pow(kolmogorov_exp))).matrix();
                    out.array() += term.array() * (zil * ustar_sq_over_f_row).array();
                }
                else if (k == v_comp) {
                    MatrixXr term = (0.95_r * fi_mat.array() /
                        (1.0_r + 2.0_r * fi_mat.array()).pow(kolmogorov_exp)).matrix();
                    out.array() += term.array() * (zil * ustar_sq_over_f_row).array();
                }
                else if (k == w_comp) {
                    // Additional quantities needed
                    MatrixXr reduced_freq_physical = scale * reduced_freq_mat;
                    MatrixXr reduced_freq_sq = reduced_freq_physical.array().square();
                    ArrayXr scaled_z_zi_sq = z_zi_sq_multiplier * z_over_zi.square(); // column vector

                    // hypot_fz = sqrt( reduced_freq_physical^2 + scaled_z_zi_sq )  (broadcast)
                    MatrixXr hypot_fz = (reduced_freq_sq.array().colwise() + scaled_z_zi_sq).sqrt();
                    MatrixXr temp_l_coeff = hypot_fz.array() / (reduced_freq_sq.array() + 0.0225_r).sqrt();

                    MatrixXr term = (0.95_r * fi_mat.array() /
                        (1.0_r + 2.0_r * fi_mat.array()).pow(kolmogorov_exp)).matrix();
                    out.array() += temp_l_coeff.array() * term.array() * (zil * ustar_sq_over_f_row).array();
                }
            }

            // ---------- High-frequency part ----------
            if (s_comp == SpecComp::both || s_comp == SpecComp::high) {
                if (k == u_comp) {
                    ArrayXr u_den = 1.0_r + 15.0_r * z_over_zi;
                    ArrayXXr fr = reduced_freq_mat.array().colwise() / u_den;
                    MatrixXr factor1 = (105.0_r * fr /
                        (1.0_r + 33.0_r * fr).pow(kolmogorov_exp)).matrix();
                    ArrayXr factor2 = temp_z_zi2 / u_den.pow(2.0_r / 3.0_r);
                    out.array() += factor1.array() * (factor2.matrix() * ustar_sq_over_f_row).array();
                }
                else if (k == v_comp) {
                    ArrayXr v_den = 1.0_r + 2.8_r * z_over_zi;
                    ArrayXXr fr = reduced_freq_mat.array().colwise() / v_den;
                    MatrixXr factor1 = (17.0_r * fr /
                        (1.0_r + 9.5_r * fr).pow(kolmogorov_exp)).matrix();
                    ArrayXr factor2 = temp_z_zi2 / v_den.pow(2.0_r / 3.0_r);
                    out.array() += factor1.array() * (factor2.matrix() * ustar_sq_over_f_row).array();
                }
                else if (k == w_comp) {
                    out.array() += (2.0_r * reduced_freq_mat.array() /
                            (1.0_r + 5.3_r * reduced_freq_mat.array().pow(kolmogorov_exp)))
                        * (temp_z_zi2.matrix() * ustar_sq_over_f_row).array();
                }
            }
        }
    };
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_SMOOTH_H
