//
// WfdwSpectrum header for turbsim CPSD; defines WfdwSpectrum and operator() overloads.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_WF_DW_H
#define VENTUSGEN_PROCESS_SPECTRUM_WF_DW_H

#include "base.h"
#include "smooth.h"

namespace ventusgen::cpsd {

    struct WfdwSpectrum
    {
        real_t zeta{};
        real_t ustar{};

        real_t mo_length{};
        real_t zi{};
        real_t clamped_zeta{};

        std::array<real_t, wind_comps> fr_l{};
        std::array<real_t, wind_comps> fr_h{};
        std::array<real_t, wind_comps> fr_wk{};
        std::array<real_t, wind_comps> pr_l{};
        std::array<real_t, wind_comps> pr_h{};
        std::array<real_t, wind_comps> pr_wk{};

        SmoothSpectrum smooth_spec;

        mutable VectorXr out_low, out_high, out_wake;
        mutable MatrixXr out_low_mat, out_high_mat, out_wake_mat;

        WfdwSpectrum(const real_t zeta, const real_t ustar, const real_t mo_length, const real_t zi) :
            zeta(zeta), ustar(ustar),
            mo_length(mo_length), zi(zi),
            clamped_zeta(zeta >= 0
                             ? std::min(zeta, 0.4_r)
                             : -std::max(zeta, -1.0_r)),
            smooth_spec(zeta >= 0 ? clamped_zeta : zeta, ustar, mo_length, zi)
        {
            const real_t cz = clamped_zeta;

            if (zeta >= 0) {
                std::array<real_t, wind_comps> pr_l_num{}, pr_l_den{}, fr_l_num{}, fr_l_den{};
                std::array<real_t, wind_comps> pr_h_num{}, pr_h_den{}, fr_h_num{}, fr_h_den{};

                // ========== Stable low-frequency part ==========
                // --- u component ---
                pr_l_num[u_comp] = 0.894383_r + std::pow(1.55915_r * cz, 3.111778_r);
                pr_l_den[u_comp] = 1.563317_r * std::exp(1.137965_r * cz);
                pr_l[u_comp] = 0.9_r * (pr_l_num[u_comp] / pr_l_den[u_comp]);

                fr_l_num[u_comp] = 0.023450_r + std::pow(0.3088194_r * cz, 1.24710_r);
                fr_l_den[u_comp] = 0.045_r + 0.209305_r * cz;
                fr_l[u_comp] = std::max(1.5_r * (fr_l_num[u_comp] / fr_l_den[u_comp] - cz), 0.1_r);

                // --- v component ---
                pr_l_num[v_comp] = 0.747514_r + std::pow(1.57011_r * cz, 1.681581_r);
                pr_l_den[v_comp] = 0.910783_r * std::exp(1.1523931_r * cz);
                pr_l[v_comp] = 0.60_r * (pr_l_num[v_comp] / pr_l_den[v_comp] - 1.75_r * cz);

                fr_l_num[v_comp] = 0.051616_r + std::pow(0.8950263_r * cz, 1.37514_r);
                fr_l_den[v_comp] = 0.160_r + 0.749661_r * cz;
                fr_l[v_comp] = 0.5_r * (fr_l_num[v_comp] / fr_l_den[v_comp]);

                // --- w component ---
                pr_l_num[w_comp] = 0.376008_r * std::exp(1.4807733_r * cz);
                pr_l_den[w_comp] = 0.539112_r * std::exp(1.124104_r * cz);
                pr_l[w_comp] = 0.6_r * (pr_l_num[w_comp] / pr_l_den[w_comp] - 2.0_r * cz);

                fr_l_num[w_comp] = 0.250375_r - 0.690491_r * cz + 2.4329342_r * cz * cz;
                fr_l_den[w_comp] = 0.350_r + 1.6431833_r * cz;
                fr_l[w_comp] = fr_l_num[w_comp] / fr_l_den[w_comp];


                // ========== High-frequency part ==========
                // --- u component ---
                pr_h_num[u_comp] = 0.149471_r + 0.028528_r * std::exp(
                    -std::exp(-((cz - 0.003580_r) / 0.0018863_r)) - ((cz - 0.0035802_r) / 0.0018863_r) + 1.0_r
                );
                pr_h_den[u_comp] = 1.563166_r * std::exp(1.137965_r * cz);
                pr_h[u_comp] = 0.35_r * (pr_h_num[u_comp] / pr_h_den[u_comp]);

                real_t temp_num = 2.66666062_r * norm_cdf(cz, 0.0034082_r, 0.0229827_r);
                // Beta1(X,A0,A1,A2,A3): A2 is the width, A3 the scale.
                temp_num += 33.942268_r * logistic_pulse(cz, 0.0160732_r, 0.0053586_r, -0.008654_r);
                fr_h_num[u_comp] = 1.0_r / temp_num;
                fr_h_den[u_comp] = 0.9170783_r * std::exp(1.152393_r * cz);
                fr_h[u_comp] = 2.25_r * (fr_h_num[u_comp] / fr_h_den[u_comp]);

                // --- v component ---
                pr_h_num[v_comp] = 0.1990569_r * norm_cdf(cz, 0.0286048_r, 0.006751_r)
                    + 0.0435354_r * norm_pdf(cz, 0.0599214_r, 0.0520877_r);
                pr_h_den[v_comp] = 0.539112_r * std::exp(1.124104_r * cz);
                pr_h[v_comp] = 0.9_r * (pr_h_num[v_comp] / pr_h_den[v_comp]);

                real_t temp = -(cz - 0.037003738_r) / 0.01612278_r;
                fr_h_num[v_comp] = 0.764910145_r + 0.654370025_r * std::exp(-std::exp(temp) + temp + 1.0_r);
                fr_h_den[v_comp] = 0.045_r + 0.209305_r * cz;
                fr_h[v_comp] = fr_h_num[v_comp] / fr_h_den[v_comp];

                // --- w component ---
                pr_h_num[w_comp] = 0.5491507_r * norm_cdf(cz, 0.0099211_r, 0.0044011_r)
                    + 0.0244484_r * norm_pdf(cz, 0.0139515_r, 0.0109543_r);
                pr_h_den[w_comp] = 0.160_r + 0.7496606_r * cz;
                pr_h[w_comp] = 0.5_r * (pr_h_num[w_comp] / pr_h_den[w_comp]);


                fr_h_num[w_comp] = 0.391962642_r + 0.546722344_r * std::exp(-0.5_r *
                    (cz - 0.023188588_r) / 0.018447575_r * (cz - 0.023188588_r) / 0.018447575_r);
                fr_h_den[w_comp] = 0.350_r + 1.6431833_r * cz;
                fr_h[w_comp] = 2.0_r * (fr_h_num[w_comp] / fr_h_den[w_comp]);

                // Spec_WF_DW's stable loop uses the Fortran variables in a shifted
                // order: u-high uses fur_oh (v frequency), v-high uses Pvr_oh (u
                // frequency formula) and fvr_oh (w peak formula), w-high uses
                // Pwr_oh (v peak formula). Replicate that de-facto mapping
                // (specs.f90:1698-1729 vs 1775-1805).
                const real_t pur_oh = pr_h[u_comp];
                const real_t pvr_oh = fr_h[u_comp];
                const real_t pwr_oh = pr_h[v_comp];
                const real_t fur_oh = fr_h[v_comp];
                const real_t fvr_oh = pr_h[w_comp];
                const real_t fwr_oh = fr_h[w_comp];
                pr_h[u_comp] = pur_oh;
                fr_h[u_comp] = fur_oh;
                pr_h[v_comp] = pvr_oh;
                fr_h[v_comp] = fvr_oh;
                pr_h[w_comp] = pwr_oh;
                fr_h[w_comp] = fwr_oh;
            }
            else {
                std::array<real_t, 3> pr_h_num{}, pr_h_den{}, fr_h_num{}, fr_h_den{};
                std::array<real_t, 3> pr_l_num{}, pr_l_den{}, fr_l_num{}, fr_l_den{};
                std::array<real_t, 3> pr_wk_num{}, pr_wk_den{}, fr_wk_num{}, fr_wk_den{};
                // ========== Unstable low-frequency part ==========
                // --- u component ---
                pr_l_num[u_comp] = 0.796264_r + 0.316895_r / (1.0_r + std::exp(-(cz - 0.082483_r) / 0.027480_r));
                pr_l_den[u_comp] = 0.07616_r + std::exp(0.303919_r * cz * 0.390906_r); // Originally EXP(0.303919*X)**0.390906
                pr_l[u_comp] = 4.0_r * (pr_l_num[u_comp] / pr_l_den[u_comp]);
                if (zi < 1600.0_r) { pr_l[u_comp] = (zi / 1600.0_r) * pr_l[u_comp]; }

                fr_l_num[u_comp] = 0.859809_r * std::exp(0.157999_r * cz);
                fr_l_den[u_comp] = 0.81459_r + 0.021942_r * cz;
                fr_l[u_comp] = 1.5_r * (fr_l_num[u_comp] / fr_l_den[u_comp]);
                if (zi > 1850.0_r) { fr_l[u_comp] = 2.6_r * (zi / 1850.0_r) * fr_l[u_comp]; }

                // --- v component ---
                pr_l_num[v_comp] = 0.812483_r + 0.1332134_r * cz;
                pr_l_den[v_comp] = 0.104132_r + std::exp(0.714674_r * cz * 0.495370_r); // Originally EXP(0.714674*X)**0.495370
                pr_l[v_comp] = pr_l_num[v_comp] / pr_l_den[v_comp];
                pr_l[v_comp] = (zi / 1600.0_r) * pr_l[v_comp]; // Unconditional scaling

                fr_l_num[v_comp] = 0.8121775_r * std::exp(-cz / 4.122e15_r) - 0.594909_r * std::exp(-cz / 0.0559581_r);
                fr_l_den[v_comp] = 0.72535_r - 0.0256291_r * cz;
                fr_l[v_comp] = 3.0_r * (fr_l_num[v_comp] / fr_l_den[v_comp]);
                fr_l[v_comp] = (zi / 1600.0_r) * fr_l[v_comp]; // Unconditional scaling

                // --- w component ---
                pr_l_num[w_comp] = 0.371298_r + 0.0425447_r * cz;
                pr_l_den[w_comp] = 0.0004375_r + std::exp(0.4145751_r * cz * 0.6091557_r); // Originally EXP(0.4145751*X)**0.6091557
                pr_l[w_comp] = 0.75_r * (pr_l_num[w_comp] / pr_l_den[w_comp]);

                fr_l_num[w_comp] = 6.05669_r * std::exp(-0.97418_r * cz);
                fr_l_den[w_comp] = 3.418386_r + 9.58012_r / (1.0_r + std::exp(-(cz - 0.0480283_r) / (-0.022657_r)));
                fr_l[w_comp] = 0.9_r * (fr_l_num[w_comp] / fr_l_den[w_comp]);

                // ========== Unstable high-frequency part ==========
                // --- u component ---
                pr_h_num[u_comp] = 0.598894_r + 0.282106_r * std::exp(-cz / 0.0594047_r);
                pr_h_den[u_comp] = 0.600977_r + 9.137681_r / (1.0_r + std::exp(-(cz + 0.830756_r) / (-0.252026_r)));
                pr_h[u_comp] = 0.1_r * (pr_h_num[u_comp] / pr_h_den[u_comp]);

                fr_h_num[u_comp] = 0.049279_r + std::exp(0.245214_r * cz * 2.478923_r); // Originally EXP(0.245214*X)**2.478923
                fr_h_den[u_comp] = -2.333556_r + 2.4111804_r / (1.0_r + std::exp(-(cz + 0.623439_r) / 0.1438076_r));
                fr_h[u_comp] = 0.3_r * (fr_h_num[u_comp] / fr_h_den[u_comp]);

                // --- v component ---
                pr_h_num[v_comp] = 0.4830249_r + 0.3703596_r * std::exp(-cz / 0.0553952_r);
                pr_h_den[v_comp] = 0.464604_r + 1.900294_r / (1.0_r + std::exp(-(cz + 0.928719_r) / (-0.317242_r)));
                pr_h[v_comp] = 5.0_r * (pr_h_num[v_comp] / pr_h_den[v_comp]);
                // specs.f90:1648 has "! Ps_h = Ps_h*Pvr_oh" commented out, so
                // TurbSim does not apply the Pvr_ih peak factor to the unstable
                // v high-frequency term. The generic operator multiplies
                // pr_h/fr_h; pr_h=1 reproduces that de-facto behavior.
                pr_h[v_comp] = 1.0_r;

                fr_h_num[v_comp] = -2.94362_r + 3.155970_r / (1.0_r + std::exp(-(cz + 0.872698_r) / 0.245246_r));
                fr_h_den[v_comp] = 0.0171463_r + 0.188081_r / (1.0_r + std::exp(-(cz + 0.711851_r) / 0.688910_r));
                fr_h[v_comp] = 2.0_r * (fr_h_num[v_comp] / fr_h_den[v_comp]);

                // --- w component ---
                pr_h_num[w_comp] = 0.320112_r + 0.229540_r * std::exp(-cz / 0.0126555_r);
                pr_h_den[w_comp] = 0.331887_r + 1.933535_r / (1.0_r + std::exp(-(cz + 1.19018_r) / (-0.3011064_r)));
                pr_h[w_comp] = 1.25_r * (pr_h_num[w_comp] / pr_h_den[w_comp]);

                fr_h_num[w_comp] = 0.7697576_r * std::exp(-cz / 3.8408779_r) - 0.561527_r * std::exp(-cz / 0.1684403_r); // Original Beta4 expansion
                fr_h_den[w_comp] = 0.512356_r - 0.044946_r / (1.0_r + std::exp(-(cz - 0.066061_r) / (-0.0121168_r)));
                fr_h[w_comp] = 1.75_r * (fr_h_num[w_comp] / fr_h_den[w_comp]);
                if (zi < 1350.0_r) { fr_h[w_comp] = (zi / 1350.0_r) * fr_h[w_comp]; }

                // ========== Unstable wake scaling (v component only) ==========
                pr_wk_num[v_comp] = 0.247754_r + 0.16703142_r * std::exp(-cz / 0.1172513_r);
                pr_wk_den[v_comp] = 0.464604_r + 1.900294_r / (1.0_r + std::exp(-(cz + 0.928719_r) / (-0.317242_r)));
                pr_wk[v_comp] = 0.05_r * (pr_wk_num[v_comp] / pr_wk_den[v_comp]);

                fr_wk_num[v_comp] = 0.72435_r / (1.0_r + std::exp(-(cz - 0.0436448_r) / 0.08527_r)); // Original Beta5 expansion
                fr_wk_den[v_comp] = 0.0171463_r + 0.188081_r / (1.0_r + std::exp(-(cz + 0.711851_r) / 0.688910_r));
                fr_wk[v_comp] = 3.0_r * (fr_wk_num[v_comp] / fr_wk_den[v_comp]);
            }
        }

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k) const
        {
            if (zeta >= 0) {
                const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec(f / fr_l[k], z, u, k);
                const real_t spec_high = pr_h[k] / fr_h[k] * smooth_spec(f / fr_h[k], z, u, k);
                return spec_low + spec_high;
            }
            const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec.cal_spec_lh(f / fr_l[k], z, u, k, SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
            const real_t spec_high = pr_h[k] / fr_h[k] * smooth_spec.cal_spec_lh(f / fr_h[k], z, u, k, SmoothSpectrum::SpecComp::high);
            const real_t spec_wake = (k == v_comp ? pr_wk[k] / fr_wk[k] * smooth_spec.cal_spec_lh(f / fr_wk[k], z, u, k, SmoothSpectrum::SpecComp::high) : 0.0_r);
            return spec_low + spec_high + spec_wake;
        }

        void operator()(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out) const
        {
            if (out_low.size() != zs.size()) {out_low.resize(zs.size());}
            if (out_high.size() != zs.size()) {out_high.resize(zs.size());}
            if (out_wake.size() != zs.size()) {out_wake.resize(zs.size());}
            if (zeta >= 0) {
                smooth_spec(f / fr_l[k], zs, us, k, out_low);
                smooth_spec(f / fr_h[k], zs, us, k, out_high);
                out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
            }
            else {
                smooth_spec.cal_spec_lh(f / fr_l[k], zs, us, k, out_low, SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
                smooth_spec.cal_spec_lh(f / fr_h[k], zs, us, k, out_high, SmoothSpectrum::SpecComp::high);
                out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
                if (k == v_comp) {
                    smooth_spec.cal_spec_lh(f / fr_wk[k], zs, us, k, out_wake, SmoothSpectrum::SpecComp::high);
                    out += pr_wk[k] / fr_wk[k] * out_wake;
                }
            }
        }

        void operator()(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out) const
        {
            if (out_low_mat.rows() != zs.size() || out_low_mat.cols() != fs.size())
                out_low_mat.resize(zs.size(), fs.size());
            if (out_high_mat.rows() != zs.size() || out_high_mat.cols() != fs.size())
                out_high_mat.resize(zs.size(), fs.size());
            if (out_wake_mat.rows() != zs.size() || out_wake_mat.cols() != fs.size())
                out_wake_mat.resize(zs.size(), fs.size());

            if (zeta >= 0) {
                smooth_spec(fs / fr_l[k], zs, us, k, out_low_mat);
                smooth_spec(fs / fr_h[k], zs, us, k, out_high_mat);
                out = pr_l[k] / fr_l[k] * out_low_mat + pr_h[k] / fr_h[k] * out_high_mat;
            } else {
                smooth_spec.cal_spec_lh(fs / fr_l[k], zs, us, k, out_low_mat,
                                        SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
                smooth_spec.cal_spec_lh(fs / fr_h[k], zs, us, k, out_high_mat,
                                        SmoothSpectrum::SpecComp::high); // Use default scale and multiplier
                out = pr_l[k] / fr_l[k] * out_low_mat + pr_h[k] / fr_h[k] * out_high_mat;

                if (k == v_comp) {
                    const VectorXr fs_wk = fs / fr_wk[k];
                    smooth_spec.cal_spec_lh(fs_wk, zs, us, k, out_wake_mat,
                                            SmoothSpectrum::SpecComp::high);
                    out += pr_wk[k] / fr_wk[k] * out_wake_mat;
                }
            }
        }

        // void operator()(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out) const
        // {
        //     if (out_low.size() != zs.size()) {out_low.resize(zs.size());}
        //     if (out_high.size() != zs.size()) {out_high.resize(zs.size());}
        //     if (out_wake.size() != zs.size()) {out_wake.resize(zs.size());}
        //     if (zeta >= 0) {
        //         smooth_spec(f / fr_l[k], zs, us, k, out_low);
        //         smooth_spec(f / fr_h[k], zs, us, k, out_high);
        //         out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
        //     }
        //     else {
        //         smooth_spec.cal_spec_lh(f / fr_l[k], zs, us, k, out_low, SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
        //         smooth_spec.cal_spec_lh(f / fr_h[k], zs, us, k, out_high, SmoothSpectrum::SpecComp::high);
        //         out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
        //         if (k == v_comp) {
        //             smooth_spec.cal_spec_lh(f / fr_wk[k], zs, us, k, out_wake, SmoothSpectrum::SpecComp::high);
        //             out += pr_wk[k] / fr_wk[k] * out_wake;
        //         }
        //     }
        // }
    };

}

#endif // VENTUSGEN_PROCESS_SPECTRUM_WF_DW_H
