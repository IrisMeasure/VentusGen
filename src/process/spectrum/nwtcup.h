//
// NwtcupSpectrum implements the NWTcup wind turbulence spectrum model.
// It stores stability, friction velocity, and length-scale parameters, and
// provides evaluation operators for single, vector, and matrix frequency inputs.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_NWTCUP_H
#define VENTUSGEN_PROCESS_SPECTRUM_NWTCUP_H

#include "smooth.h"
#include "../../core/aliases.h"

namespace ventusgen::cpsd {

    struct NwtcupSpectrum
    {
        real_t zeta{};
        real_t ustar{};

        real_t mo_length{};
        real_t zi{};
        real_t clamped_zeta{};

        std::array<real_t, wind_comps> fr_l{};
        std::array<real_t, wind_comps> fr_h{};
        std::array<real_t, wind_comps> pr_l{};
        std::array<real_t, wind_comps> pr_h{};

        SmoothSpectrum smooth_spec;

        mutable VectorXr out_low, out_high;
        mutable MatrixXr out_low_mat, out_high_mat;

        NwtcupSpectrum(const real_t zeta, const real_t ustar, const real_t mo_length, const real_t zi) :
            zeta(zeta), ustar(ustar),
            mo_length(mo_length), zi(zi),
            clamped_zeta(zeta >= 0
                             ? std::clamp(zeta, 0.005_r, 3.5_r)
                             : std::abs(std::clamp(zeta, -0.5_r, -0.025_r))),
            smooth_spec (zeta >= 0 ? clamped_zeta : zeta, ustar, mo_length, zi)
        {
            if (zeta >= 0) {
                const auto cz = clamped_zeta;

                fr_l[u_comp] = 0.096376774_r * std::pow(cz, -0.315715361_r) * std::exp(-0.385026736_r * cz);
                fr_h[u_comp] = 1.690996304_r * std::pow(cz, -0.340366943_r) * std::exp(-0.132661086_r * cz);
                pr_l[u_comp] = 1.209487882_r * std::pow(cz, 0.052273494_r) * std::exp(0.189014328_r * cz);
                pr_h[u_comp] = 0.224103219_r * std::pow(cz, 0.169561956_r) * std::exp(0.222723480_r * cz);

                fr_l[v_comp] = 0.032285308_r * std::pow(cz, -0.387804427_r) * std::exp(-0.388660410_r * cz);
                fr_h[v_comp] = 0.473438689_r * std::pow(cz, -0.441450751_r) * std::exp(0.290697895_r * cz);
                pr_l[v_comp] = 1.285421087_r * std::pow(cz, 0.006644801_r) * std::exp(0.354496483_r * cz);
                pr_h[v_comp] = 0.991251080_r * std::pow(cz, 0.343831230_r) * std::exp(-0.605373943_r * cz);

                fr_l[w_comp] = 0.097156827_r * std::pow(cz, -0.096412942_r) * std::exp(-0.616256651_r * cz);
                fr_h[w_comp] = 0.469904415_r * std::pow(cz, -0.218253779_r) * std::exp(-0.157526974_r * cz);
                pr_l[w_comp] = 0.368138932_r * std::pow(cz, 0.093776256_r) * std::exp(0.109020969_r * cz);
                pr_h[w_comp] = 0.638868926_r * std::pow(cz, 0.035396647_r) * std::exp(-0.031884105_r * cz);

                fr_l[u_comp] = std::clamp(fr_l[u_comp], 0.015_r, 0.40_r);
                fr_h[u_comp] = std::clamp(fr_h[u_comp], 0.35_r, 10.0_r);
                pr_l[u_comp] = std::clamp(pr_l[u_comp], 0.8_r, 2.25_r);
                pr_h[u_comp] = std::clamp(pr_h[u_comp], 0.05_r, 0.8_r);

                fr_l[v_comp] = std::clamp(fr_l[v_comp], 0.003_r, 0.23_r);
                fr_h[v_comp] = std::clamp(fr_h[v_comp], 0.25_r, 3.0_r);
                pr_l[v_comp] = std::clamp(pr_l[v_comp], 0.95_r, 2.25_r);
                pr_h[v_comp] = std::clamp(pr_h[v_comp], 0.2_r, 1.0_r);

                fr_l[w_comp] = std::clamp(fr_l[w_comp], 0.006_r, 0.175_r);
                fr_h[w_comp] = std::clamp(fr_h[w_comp], 0.2_r, 1.25_r);
                pr_l[w_comp] = std::clamp(pr_l[w_comp], 0.2_r, 0.75_r);
                pr_h[w_comp] = std::clamp(pr_h[w_comp], 0.25_r, 1.0_r);
            }
            else {
                const real_t cz = std::abs(std::clamp(zeta, -0.5_r, -0.025_r));
                const real_t cu = std::clamp(ustar, 0.2_r, 1.4_r);

                fr_l[u_comp] = 0.08825035_r * std::pow(cz, -0.08806865_r) * std::pow(cu, -0.26295052_r) * std::exp(
                    1.74135233_r * cz + 1.86785832_r * cu);
                fr_h[u_comp] = 1.34307411_r * std::pow(cz, -0.55126969_r) * std::pow(cu, -0.07034031_r) * std::exp(
                    0.40185202_r * cz - 0.55083463_r * cu);
                pr_l[u_comp] = 57.51578485_r * std::pow(cz, -1.89080610_r) * std::pow(cu, 4.03260796_r) * std::exp(
                    6.09158000_r * cz - 7.47414385_r * cu);
                pr_h[u_comp] = 4.52702491_r * std::pow(cz, 0.72447070_r) * std::pow(cu, -0.10602646_r) * std::exp(
                    -3.73265876_r * cz - 0.49429015_r * cu);

                fr_l[v_comp] = 0.58374913_r * std::pow(cz, -0.53220033_r) * std::pow(cu, 1.49509302_r) * std::exp(
                    3.61867635_r * cz - 0.98540722_r * cu);
                fr_h[v_comp] = 4.30596626_r * std::pow(cz, 0.31302745_r) * std::pow(cu, -0.26457011_r) * std::exp(
                    -1.41513284_r * cz + 0.91503248_r * cu);
                pr_l[v_comp] = 32.06436225_r * std::pow(cz, -1.43676866_r) * std::pow(cu, 3.57797045_r) * std::exp(
                    5.31617813_r * cz - 5.76800891_r * cu);
                pr_h[v_comp] = 3.93109762_r * std::pow(cz, 0.57974534_r) * std::pow(cu, -0.20510478_r) * std::exp(
                    -4.85367443_r * cz - 0.61610914_r * cu);

                fr_l[w_comp] = 0.81092087_r * std::pow(cz, -0.03483105_r) * std::pow(cu, 0.58332966_r) * std::exp(
                    -0.10731274_r * cz - 0.16463702_r * cu);
                fr_h[w_comp] = 1.05515450_r * std::pow(cz, -0.25002535_r) * std::pow(cu, 0.14528047_r) * std::exp(
                    1.00641958_r * cz - 0.67569359_r * cu);
                pr_l[w_comp] = 6.60003543_r * std::pow(cz, -0.45005503_r) * std::pow(cu, 1.35937877_r) * std::exp(
                    2.45632937_r * cz - 1.98267575_r * cu);
                pr_h[w_comp] = 16.56290180_r * std::pow(cz, 0.40464339_r) * std::pow(cu, 0.82276250_r) * std::exp(
                    -3.92300971_r * cz - 1.82957067_r * cu);

                fr_l[u_comp] = std::clamp(fr_l[u_comp], 0.2_r, 1.50_r);
                fr_h[u_comp] = std::clamp(fr_h[u_comp], 0.1_r, 8.0_r);
                pr_l[u_comp] = std::clamp(pr_l[u_comp], 1.0_r, 8.0_r);
                pr_h[u_comp] = std::clamp(pr_h[u_comp], 0.1_r, 1.2_r);

                fr_l[v_comp] = std::clamp(fr_l[v_comp], 0.12_r, 2.3_r);
                fr_h[v_comp] = std::clamp(fr_h[v_comp], 1.8_r, 7.5_r);
                pr_l[v_comp] = std::clamp(pr_l[v_comp], 0.2_r, 8.0_r);
                pr_h[v_comp] = std::clamp(pr_h[v_comp], 0.2_r, 0.9_r);

                fr_l[w_comp] = std::clamp(fr_l[w_comp], 0.2_r, 1.4_r);
                fr_h[w_comp] = std::clamp(fr_h[w_comp], 0.95_r, 1.75_r);
                pr_l[w_comp] = std::clamp(pr_l[w_comp], 1.0_r, 7.0_r);
                pr_h[w_comp] = std::clamp(pr_h[w_comp], 0.3_r, 1.0_r);
            }
        }

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k) const
        {
            if (zeta >= 0) {
                const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec(f / fr_l[k], z, u, k);
                const real_t spec_high = pr_h[k] / fr_h[k] * smooth_spec(f / fr_h[k], z, u, k);
                return spec_low + spec_high;
            }
            const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec.cal_spec_lh(f / fr_l[k], z, u, k, SmoothSpectrum::SpecComp::low, fr_l[k]);
            const real_t spec_high = pr_h[k] / fr_h[k] * smooth_spec.cal_spec_lh(f / fr_h[k], z, u, k, SmoothSpectrum::SpecComp::high);
            return spec_low + spec_high;
        }

        void operator()(const real_t f, const VectorXr& zs, const VectorXr& us, const int k, VectorXr& out) const
        {
            if (out_low.size() != zs.size()) out_low.resize(zs.size());
            if (out_high.size() != zs.size()) out_high.resize(zs.size());
            if (zeta >= 0) {
                smooth_spec(f / fr_l[k], zs, us, k, out_low);
                smooth_spec(f / fr_h[k], zs, us, k, out_high);
            }
            else {
                smooth_spec.cal_spec_lh(f / fr_l[k], zs, us, k, out_low, SmoothSpectrum::SpecComp::low, fr_l[k]);
                smooth_spec.cal_spec_lh(f / fr_h[k], zs, us, k, out_high, SmoothSpectrum::SpecComp::high);
            }
            out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
        }

        void operator()(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out) const
        {
            if (out_low_mat.rows() != zs.size() || out_low_mat.cols() != fs.size() ) out_low_mat.resize(zs.size(), fs.size());
            if (out_high_mat.rows() != zs.size() || out_high_mat.cols() != fs.size() ) out_high_mat.resize(zs.size(), fs.size());
            if (zeta >= 0) {
                smooth_spec(fs / fr_l[k], zs, us, k, out_low_mat);
                smooth_spec(fs / fr_h[k], zs, us, k, out_high_mat);
            }
            else {
                smooth_spec.cal_spec_lh(fs / fr_l[k], zs, us, k, out_low_mat, SmoothSpectrum::SpecComp::low, fr_l[k]);
                smooth_spec.cal_spec_lh(fs / fr_h[k], zs, us, k, out_high_mat, SmoothSpectrum::SpecComp::high);
            }
            out = pr_l[k] / fr_l[k] * out_low_mat + pr_h[k] / fr_h[k] * out_high_mat;
        }
    };
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_NWTCUP_H
