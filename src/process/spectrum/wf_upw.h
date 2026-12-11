//
// Defines WfupwSpectrum for the WF/UPW wind spectrum model. It computes
// low- and high-frequency power and filter coefficients for u, v, and w
// components under stable and unstable stratification, and provides
// evaluation operators for scalar, vector, and matrix inputs.

#ifndef VENTUSGEN_PROCESS_SPECTRUM_WF_UPW_H
#define VENTUSGEN_PROCESS_SPECTRUM_WF_UPW_H

#include "base.h"
#include "smooth.h"

namespace ventusgen::cpsd {

    struct WfupwSpectrum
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

        WfupwSpectrum(const real_t zeta, const real_t ustar, const real_t mo_length, const real_t zi) :
            zeta(zeta), ustar(ustar),
            mo_length(mo_length), zi(zi),
            clamped_zeta(zeta >= 0
                             ? std::min(zeta, 0.15_r)
                             : -std::max(zeta, -1.00_r)),
            smooth_spec(zeta >= 0 ? clamped_zeta : zeta, ustar, mo_length, zi)
        {
            const real_t cz = clamped_zeta;

            if (zeta >= 0) {
                std::array<real_t, wind_comps> pr_l_num{}, pr_l_den{};
                std::array<real_t, wind_comps> fr_l_num{}, fr_l_den{};

                // u component (0) - low frequency
                pr_l_num[u_comp] = 0.88418_r + std::pow(11.665367_r * cz, 0.794753_r);
                pr_l_den[u_comp] = 1.55288_r * std::exp(1.56925_r * cz);
                pr_l[u_comp] = 1.50_r * (pr_l_num[u_comp] / pr_l_den[u_comp]);

                fr_l_num[u_comp] = 0.009709_r + std::pow(0.4266236_r * cz, 1.644925_r);
                fr_l_den[u_comp] = 0.045_r + 0.212038_r * cz;
                real_t fur_il = 2.00_r * (fr_l_num[u_comp] / fr_l_den[u_comp]);
                fr_l[u_comp] = std::abs(fur_il - 3.0_r * cz);

                // v component (1) - low frequency
                pr_l_num[v_comp] = 0.4671733_r + 4.3093084_r * std::pow(cz, 0.859202_r);
                pr_l_den[v_comp] = 0.90382_r * std::exp(1.59076_r * cz);
                pr_l[v_comp] = 0.75_r * (pr_l_num[v_comp] / pr_l_den[v_comp]);

                fr_l_num[v_comp] = 0.0220509_r + std::pow(0.93256713_r * cz, 1.719292_r);
                fr_l_den[v_comp] = 0.160_r + 0.74985_r * cz;
                fr_l[v_comp] = 1.15_r * (fr_l_num[v_comp] / fr_l_den[v_comp]);

                // w component (2) - low frequency
                pr_l_num[w_comp] = 0.076136_r + 2.644456_r * std::pow(cz, 1.207014_r);
                pr_l_den[w_comp] = 0.533202_r * std::exp(1.51415_r * cz);
                pr_l[w_comp] = (pr_l_num[w_comp] / pr_l_den[w_comp]) - 1.75_r * cz;

                fr_l_num[w_comp] = 0.0351474_r + std::pow(1.4410838_r * cz, 1.833043_r);
                fr_l_den[w_comp] = 0.350_r + 1.645667_r * cz;
                fr_l[w_comp] = fr_l_num[w_comp] / fr_l_den[w_comp];

                std::array<real_t, wind_comps> pr_h_num{}, pr_h_den{};
                std::array<real_t, wind_comps> fr_h_num{}, fr_h_den{};

                // u component (0) - high frequency
                pr_h_num[u_comp] = 0.8029768_r + std::pow(1.708247_r * cz, 3.669245_r);
                pr_h_den[u_comp] = 1.5431_r * std::exp(1.6379_r * cz);
                pr_h[u_comp] = 0.01_r * (pr_h_num[u_comp] / pr_h_den[u_comp]);

                fr_h_num[u_comp] = 0.042393_r + std::pow(1.28175_r * cz, 1.409066_r);
                fr_h_den[u_comp] = 0.045_r + 0.21137_r * cz;
                fr_h[u_comp] = 3.5_r * (fr_h_num[u_comp] / fr_h_den[u_comp]);

                // v component (1) - high frequency
                pr_h_num[v_comp] = 0.419234_r + std::pow(2.759119_r * cz, 1.4483715_r);
                pr_h_den[v_comp] = 0.89717_r * std::exp(1.67034_r * cz);
                pr_h[v_comp] = 1.30_r * (pr_h_num[v_comp] / pr_h_den[v_comp]);

                fr_h_num[v_comp] = 0.220831_r + std::pow(0.630632_r * cz, 0.8120686_r);
                fr_h_den[v_comp] = 0.160_r + 0.74876_r * cz;
                fr_h[v_comp] = 1.25_r * (fr_h_num[v_comp] / fr_h_den[v_comp]);

                // w component (2) - high frequency (has special condition)
                pr_h_num[w_comp] = 0.239692_r + std::pow(2.3531204_r * cz, 1.062937_r);
                pr_h_den[w_comp] = 0.5324_r * std::exp(1.6314_r * cz);
                real_t temp_pr_h_w = pr_h_num[w_comp] / pr_h_den[w_comp];
                temp_pr_h_w = temp_pr_h_w - 2.0_r * cz;
                if (temp_pr_h_w <= 0.0_r) { temp_pr_h_w = 1.0_r; }
                pr_h[w_comp] = 1.5_r * temp_pr_h_w;

                fr_h_num[w_comp] = 0.382558_r + std::pow(1.3640485_r * cz, 1.524565_r);
                fr_h_den[w_comp] = 0.350_r + 1.638806_r * cz;
                fr_h[w_comp] = 1.5_r * (fr_h_num[w_comp] / fr_h_den[w_comp]);
            }
            else {
                constexpr real_t zi_uv_lim = 1350.0_r;
                constexpr real_t zi_w_lim = 1600.0_r;

                std::array<real_t, wind_comps> pr_l_num{}, pr_l_den{};
                std::array<real_t, wind_comps> fr_l_num{}, fr_l_den{};

                // u component (0)
                pr_l_num[u_comp] = -0.436922_r + 2.784789_r / (1.0_r + std::exp(-(cz - 0.104094_r) / 0.136708_r));
                pr_l_den[u_comp] = 0.1392684_r + 1.7396251_r * cz;
                pr_l[u_comp] = 2.00_r * (pr_l_num[u_comp] / pr_l_den[u_comp]);

                fr_l_num[u_comp] = 0.467962_r + 0.9270681_r * std::exp(-cz / 0.02039003_r);
                fr_l_den[u_comp] = 0.759259_r - 0.1448362_r * cz; // Original comment: X < 5.24
                fr_l[u_comp] = fr_l_num[u_comp] / fr_l_den[u_comp]; // fur_il has no extra coefficient

                // v component (1) - low frequency denominator reuses u component Den
                pr_l_num[v_comp] = 0.467006_r + std::pow(5.3032075_r * cz, 1.1713260_r);
                pr_l_den[v_comp] = 0.1425146_r + 2.2011562_r * cz;
                pr_l[v_comp] = 0.25_r * (pr_l_num[v_comp] / pr_l_den[v_comp]);

                fr_l_num[v_comp] = 0.369625_r + 1.0772852_r * std::exp(-cz / 0.0210098_r);
                fr_l_den[v_comp] = 0.759259_r - 0.1448362_r * cz; // Reuse u component Den
                real_t fvr_il = 2.25_r * (fr_l_num[v_comp] / fr_l_den[v_comp]);
                if (zi > zi_uv_lim) { fvr_il = (zi / zi_uv_lim) * fvr_il; }
                fr_l[v_comp] = fvr_il;

                // w component (2)
                pr_l_num[w_comp] = 0.086908_r + std::pow(2.3719755_r * cz, 1.3106297_r);
                pr_l_den[w_comp] = 0.00251981_r + std::pow(0.50642167_r * cz, 0.6607754_r);
                pr_l[w_comp] = pr_l_num[w_comp] / pr_l_den[w_comp]; // Pwr_il has no coefficient

                fr_l_num[w_comp] = 3.39482_r * std::exp(0.279914_r * cz);
                fr_l_den[w_comp] = 4.59769_r + 12.58881_r * std::exp(-cz / 0.03351852_r);
                real_t fwr_il = 2.25_r * (fr_l_num[w_comp] / fr_l_den[w_comp]);
                if (zi > zi_w_lim) { fwr_il = 4.0_r * (zi / zi_w_lim) * fwr_il; }
                fr_l[w_comp] = fwr_il;

                std::array<real_t, wind_comps> pr_h_num{}, pr_h_den{};
                std::array<real_t, wind_comps> fr_h_num{}, fr_h_den{};

                pr_h_num[u_comp] = 0.691114_r + 0.0791666_r * cz;
                pr_h_den[u_comp] = 0.77991_r + 0.1761624_r / (1.0_r + std::exp(-(cz - 0.0405364_r) / (-0.0184402_r)));
                real_t temp_pr_h_u = 0.10_r * (pr_h_num[u_comp] / pr_h_den[u_comp]);
                if (zi > zi_uv_lim) { temp_pr_h_u = (zi / zi_uv_lim) * temp_pr_h_u; }
                pr_h[u_comp] = temp_pr_h_u;

                fr_h_num[u_comp] = 0.047465_r + 0.0132692_r * cz;
                fr_h_den[u_comp] = 0.0599494_r - 0.0139033_r * std::exp(-cz / 0.02603846_r);
                real_t fur_ih = 1.75_r * (fr_h_num[u_comp] / fr_h_den[u_comp]);
                if (zi > zi_uv_lim) { fur_ih = (zi / zi_uv_lim) * fur_ih; }
                fr_h[u_comp] = fur_ih;

                // v component (1)
                pr_h_num[v_comp] = 0.421958_r * std::exp(0.20739895_r * cz);
                pr_h_den[v_comp] = 0.5247865_r + 0.0419204_r / (1.0_r + std::exp(-(cz - 0.0434172_r) / (-0.0179269_r)));
                pr_h[v_comp] = pr_h_num[v_comp] / pr_h_den[v_comp]; // Pvr_ih has no extra coefficient

                fr_h_num[v_comp] = 0.18377384_r * std::exp(0.2995136_r * cz);
                fr_h_den[v_comp] = 0.1581509_r + 0.09501906_r * cz;
                real_t fvr_ih = 1.50_r * (fr_h_num[v_comp] / fr_h_den[v_comp]);
                if (zi > zi_uv_lim) { fvr_ih = (zi / zi_uv_lim) * fvr_ih; }
                fr_h[v_comp] = fvr_ih;

                // w component (2)
                pr_h_num[w_comp] = 0.222875_r + 0.1347188_r * cz;
                pr_h_den[w_comp] = 0.3542331_r + 0.0168806_r / (1.0_r + std::exp(-(cz - 0.0388899_r) / (-0.0220998_r)));
                real_t temp_pr_h_w = 0.80_r * (pr_h_num[w_comp] / pr_h_den[w_comp]);
                pr_h[w_comp] = temp_pr_h_w;

                fr_h_num[w_comp] = 0.3419874_r + 0.24985029_r * std::exp(-cz / 0.02619489_r);
                fr_h_den[w_comp] = 0.451295_r + 0.2355227_r * cz;
                real_t fwr_ih = 2.0_r * (fr_h_num[w_comp] / fr_h_den[w_comp]);
                if (zi > zi_w_lim) { fwr_ih = 0.35_r * (zi / zi_w_lim) * fwr_ih; }
                fr_h[w_comp] = fwr_ih;
            }
        }

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k) const
        {
            if (zeta >= 0) {
                const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec(f / fr_l[k], z, u, k);
                const real_t spec_high = pr_h[k] / fr_h[k] * smooth_spec(f / fr_h[k], z, u, k);
                return spec_low + spec_high;
            }
            // Pass 0.3 to the filter term, matching the reference implementation
            const real_t spec_low = pr_l[k] / fr_l[k] * smooth_spec.cal_spec_lh(f / fr_l[k], z, u, k, SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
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
                smooth_spec.cal_spec_lh(f / fr_l[k], zs, us, k, out_low, SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
                smooth_spec.cal_spec_lh(f / fr_h[k], zs, us, k, out_high, SmoothSpectrum::SpecComp::high);
            }
            out = pr_l[k] / fr_l[k] * out_low + pr_h[k] / fr_h[k] * out_high;
        }

        void operator()(const VectorXr& fs, const VectorXr& zs, const VectorXr& us, const int k, Eigen::Ref<MatrixXr> out) const
        {
            // Ensure temporary matrix sizes are correct (reuse member variables to avoid dynamic allocation each time)
            if (out_low_mat.rows() != zs.size() || out_low_mat.cols() != fs.size())
                out_low_mat.resize(zs.size(), fs.size());
            if (out_high_mat.rows() != zs.size() || out_high_mat.cols() != fs.size())
                out_high_mat.resize(zs.size(), fs.size());

            // Scaled frequency vector
            const VectorXr fs_l = fs / fr_l[k];
            const VectorXr fs_h = fs / fr_h[k];

            if (zeta >= 0) {
                smooth_spec(fs_l, zs, us, k, out_low_mat);
                smooth_spec(fs_h, zs, us, k, out_high_mat);
            } else {
                smooth_spec.cal_spec_lh(fs_l, zs, us, k, out_low_mat,
                                        SmoothSpectrum::SpecComp::low, fr_l[k], 0.3_r);
                smooth_spec.cal_spec_lh(fs_h, zs, us, k, out_high_mat,
                                        SmoothSpectrum::SpecComp::high);
            }
            out = pr_l[k] / fr_l[k] * out_low_mat + pr_h[k] / fr_h[k] * out_high_mat;
        }
    };

}

#endif // VENTUSGEN_PROCESS_SPECTRUM_WF_UPW_H
