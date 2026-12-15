// Empirical coherence correction coefficients for wind turbine turbulence simulation.
// Provides CohDecOffset and functions for NWT CUP, WF upwind, and WF downwind models.

#ifndef VENTUSGEN_RESOLVER_EMPIRICAL_H
#define VENTUSGEN_RESOLVER_EMPIRICAL_H

#include <algorithm>
#include <array>
#include <cmath>

#include "../core/aliases.h"
#include "../core/constants.h"

namespace ventusgen::resolver {
    struct CohDecOffset
    {
        std::array<real_t, wind_comps> decrements{};
        std::array<real_t, wind_comps> offsets{};
    };


    inline int get_u_bin(const real_t u_hub)
    {
        if (u_hub <= 4.0_r) return 0;
        if (u_hub <= 6.0_r) return 1;
        if (u_hub <= 8.0_r) return 2;
        if (u_hub <= 10.0_r) return 3;
        if (u_hub <= 12.0_r) return 4;
        if (u_hub <= 14.0_r) return 5;
        if (u_hub <= 16.0_r) return 6;
        if (u_hub <= 18.0_r) return 7;
        if (u_hub <= 20.0_r) return 8;
        if (u_hub <= 22.0_r) return 9;
        if (u_hub <= 24.0_r) return 10;
        return 11; // > 24
    };

    inline int get_rich_no_cat(const real_t rich_no)
    {
        if (rich_no <= -1.0_r) return 0;
        if (rich_no <= 0.0_r) return 1;
        if (rich_no <= 0.1_r) return 2;
        if (rich_no <= 0.25_r) return 3;
        return 4;
    }

    inline CohDecOffset cal_nwtcup_coh_coeffs(const real_t z_hub, const real_t u_hub, const real_t rich_no)
    {
        CohDecOffset empirical_coeffs{};
        const real_t cz_hub = std::clamp(z_hub, 25.0_r, 50.0_r);
        real_t crich_no; // "c" for clamped
        const int u_bin = get_u_bin(u_hub);
        MatrixX3r coeffs(10, 3);

        switch (u_bin) {
        case 0: {
            // u_hub <= 4
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 8.1767E+00, -3.1018E-01, 3.3055E-01, 4.4232E-03, 4.6550E-01,
                -2.4582E-02, -5.8568E-06, -8.7873E-02, 1.3070E-02, 3.1871E-04;
            coeffs.col(1) << 5.8003E+00, -2.0838E-01, 2.8727E-01, 2.8669E-03, 6.9669E-01,
                -8.2249E-03, -2.4732E-06, -1.0826E-01, 9.9973E-03, 1.8546E-05;
            coeffs.col(2) << 5.9625E+00, -2.9247E-01, -9.3269E-01, 4.4089E-03, 1.3779E-01,
                2.6993E-02, -6.1784E-06, -7.2920E-02, 1.7028E-02, -3.3753E-04;
            break;
        }
        case 1: {
            // 4 < u_hub <= 6
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 1.2891E+01, -4.8265E-01, 3.5549E+00, 6.6099E-03, 8.2275E-01,
                -1.5913E-01, -7.9740E-06, -1.2357E-02, 3.2084E-03, 1.7145E-03;
            coeffs.col(1) << 8.0267E+00, -2.5275E-01, 1.3801E+00, 3.2447E-03, 1.6004E+00,
                -3.2592E-02, -5.1265E-06, -9.8552E-02, -1.3513E-02, 2.8075E-04;
            coeffs.col(2) << 7.9593E+00, -3.6336E-01, 1.4974E+00, 5.4012E-03, 9.5041E-01,
                -1.0152E-01, -1.0865E-05, 4.3121E-02, -3.2447E-03, 1.3797E-03;
            break;
        }
        case 2: {
            // 6 < u_hub <= 8
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 1.3702E+01, -4.4674E-01, 3.7943E+00, 5.9350E-03, 9.6026E-01,
                -1.7425E-01, -7.2917E-06, -8.8426E-02, 5.1530E-03, 2.0554E-03;
            coeffs.col(1) << 9.2471E+00, -2.6247E-01, 1.4504E+00, 3.2436E-03, 1.8823E+00,
                -3.2180E-02, -5.9491E-06, -2.0100E-01, -1.7619E-02, 3.8519E-04;
            coeffs.col(2) << 8.9439E+00, -3.8885E-01, 2.2175E+00, 5.6207E-03, 7.6040E-01,
                -1.3502E-01, -9.2514E-06, 1.9269E-02, 3.8862E-03, 1.7674E-03;
            break;
        }
        case 3: {
            // 8 < u_hub <= 10
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 1.9061E+01, -4.5354E-01, 7.5961E+00, 5.2422E-03, 1.5158E+00,
                -2.4908E-01, -2.5277E-06, -1.6660E-01, 1.1369E-02, 3.0156E-03;
            coeffs.col(1) << 1.3362E+01, -3.3806E-01, 7.0401E+00, 4.5349E-03, 2.6798E+00,
                -2.3637E-01, -9.9075E-06, -2.2373E-01, -1.6644E-03, 2.3879E-03;
            coeffs.col(2) << 8.8401E+00, -2.9945E-01, 3.7883E+00, 4.4581E-03, 2.0417E+00,
                -2.7852E-01, -7.0750E-06, -6.2618E-02, 1.4646E-02, 3.8512E-03;
            break;
        }
        case 4: {
            // 10 < u_hub <= 12
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 3.4011E+01, -1.2590E+00, 1.6320E+01, 1.9225E-02, 6.8346E+00,
                -8.8950E-01, -6.2453E-05, -2.4945E-01, -4.3892E-02, 1.2078E-02;
            coeffs.col(1) << 1.7135E+01, -4.0754E-01, 1.0282E+01, 5.7832E-03, 6.3056E+00,
                -2.8536E-01, -3.0216E-05, -5.3170E-01, -5.7090E-02, 2.8463E-03;
            coeffs.col(2) << 1.3002E+01, -4.8326E-01, 3.2819E+00, 7.8800E-03, 2.7094E+00,
                -2.5714E-01, -3.0117E-05, -2.1404E-01, -4.2711E-03, 4.1067E-03;
            break;
        }
        case 5: {
            // 12 < u_hub <= 14
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 2.6682E+01, -9.7229E-01, 1.3191E+01, 1.7604E-02, -1.3537E+00,
                -6.4082E-01, -7.8242E-05, 1.7548E-01, 9.7417E-02, 1.0259E-02;
            coeffs.col(1) << 1.7083E+01, -4.7346E-01, 1.3515E+01, 7.7832E-03, 5.8633E-01,
                -6.1815E-01, -3.3752E-05, -1.7300E-01, 4.3584E-02, 8.9289E-03;
            coeffs.col(2) << 1.6015E+01, -6.3912E-01, 1.3137E+01, 9.4757E-03, 2.5549E+00,
                -8.1438E-01, -1.5565E-05, 2.9244E-02, 2.2779E-02, 1.1982E-02;
            break;
        }
        case 6: {
            // 14 < u_hub <= 16
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 2.9459E+01, -7.3181E-01, 9.4613E+00, 9.2172E-03, 6.1086E+00,
                -4.9990E-01, -2.9994E-05, -6.9606E-01, -8.5076E-03, 8.1330E-03;
            coeffs.col(1) << 1.7540E+01, -2.6071E-01, 9.3639E+00, 1.3341E-03, 9.4294E+00,
                -4.2565E-01, -2.7836E-06, -6.7708E-01, -6.9127E-02, 6.2290E-03;
            coeffs.col(2) << 1.2792E+01, -4.6469E-01, 4.6350E+00, 1.0633E-02, 1.8523E+00,
                -3.2417E-01, -8.5038E-05, -2.2253E-01, -7.3351E-04, 5.4781E-03;
            break;
        }
        case 7: {
            // 16 < u_hub <= 18
            crich_no = std::clamp(rich_no, -1.0_r, 1.0_r);
            coeffs.col(0) << 1.7775E+01, 4.5287E-01, 1.6417E+01, -2.3724E-02, 5.8998E+00,
                -5.3502E-01, 2.6202E-04, -9.9466E-02, 4.1386E-02, 4.5663E-03;
            coeffs.col(1) << 1.2022E+01, 2.4246E-01, 1.3875E+01, -1.1725E-02, 5.1917E+00,
                -5.4329E-01, 1.1893E-04, -2.0308E-01, 6.5256E-02, 5.6597E-03;
            coeffs.col(2) << 1.2680E+01, -1.4768E-01, 7.1498E+00, -3.0341E-03, 1.9747E+00,
                -3.8374E-01, 7.0412E-05, 2.2297E-01, 5.9943E-02, 5.3514E-03;
            break;
        }
        case 8: {
            // 18 < u_hub <= 20
            crich_no = std::clamp(rich_no, -0.5_r, 1.0_r);
            coeffs.col(0) << 3.1187E+01, -6.8540E-01, 7.1288E+00, 1.1923E-02, 8.8547E+00,
                6.3133E-02, -9.4673E-05, -2.5710E+00, -5.4077E-02, -1.2797E-04;
            coeffs.col(1) << 1.2664E+01, 9.1858E-02, 1.9050E+01, -2.8868E-03, 7.2969E+00,
                -4.4573E-01, -6.1033E-06, -2.0960E+00, -1.9913E-02, 4.9023E-03;
            coeffs.col(2) << 2.2146E+01, -7.6940E-01, 1.1948E+01, 1.0400E-02, 5.0034E+00,
                -4.3958E-01, -2.5936E-05, -3.0848E-01, -6.3381E-02, 5.1204E-03;
            break;
        }
        case 9: {
            // 20 < u_hub <= 22
            crich_no = std::clamp(rich_no, -0.5_r, 1.0_r);
            coeffs.col(0) << 2.5165E+01, -7.7660E-02, 1.9692E+01, -1.1794E-02, 9.8635E+00,
                -2.5520E-01, 2.0573E-04, -4.9850E+00, 1.1272E-01, 1.3267E-03;
            coeffs.col(1) << 2.1691E+01, -3.1787E-01, 3.2327E+01, -4.5546E-03, 1.1194E+01,
                -8.0823E-01, 1.4306E-04, -4.3418E+00, 7.3163E-02, 6.3637E-03;
            coeffs.col(2) << 1.4634E+01, -3.9394E-01, 1.1617E+01, 5.6387E-03, 5.4799E+00,
                -3.9011E-01, -1.0420E-05, -2.4279E+00, 6.6452E-02, 4.9504E-03;
            break;
        }
        case 10: {
            // 22 < u_hub <= 24
            crich_no = std::clamp(rich_no, -0.5_r, 1.0_r);
            coeffs.col(0) << 7.3816E+00, 1.0538E+00, 2.1578E+01, -3.3487E-02, -6.4986E+00,
                -8.6782E-01, 3.2397E-04, 1.1412E+00, 2.2982E-01, 1.4660E-02;
            coeffs.col(1) << 6.5302E+00, 1.0524E+00, 2.4596E+01, -4.1648E-02, 4.0584E+00,
                -6.1130E-01, 4.5468E-04, -3.6547E+00, 2.3176E-01, 8.4385E-03;
            coeffs.col(2) << 1.3424E+01, 2.6104E-02, 7.6014E+00, -1.2744E-02, 1.0735E+01,
                2.2086E-01, 1.9309E-04, -5.9548E+00, 8.6483E-02, -3.9550E-03;
            break;
        }
        default: {
            // 24 < u_hub
            crich_no = std::clamp(rich_no, -0.5_r, 1.0_r);
            coeffs.col(0) << -1.6629E+01, 1.3094E+00, -4.4183E+00, -8.4860E-03, -1.3800E+01,
                -5.5221E-01, -5.6659E-05, 8.1834E+00, -8.2497E-03, 1.8383E-02;
            coeffs.col(1) << 3.4796E+00, 7.1144E-01, 1.2153E+01, -2.7309E-02, 1.0003E+00,
                -6.3570E-01, 3.4424E-04, -8.5038E-01, 1.2822E-01, 1.3181E-02;
            coeffs.col(2) << 2.7014E+00, 1.1794E-01, 2.1378E+00, 4.5539E-03, 1.6899E+00,
                1.2254E-01, -9.6940E-05, -2.3430E-01, -2.3826E-02, 5.5964E-05;
            break;
        }
        }

        const real_t cz_hub_sq = cz_hub * cz_hub;
        const real_t cz_hub_cb = cz_hub * cz_hub_sq;
        const real_t crich_no_sq = crich_no * crich_no;
        const real_t crich_no_cb = crich_no * crich_no_sq;
        RowVectorXr terms(10);
        terms << 1.0, cz_hub, crich_no, cz_hub_sq, crich_no_sq, cz_hub * crich_no, cz_hub_cb, crich_no_cb, cz_hub * crich_no_sq, cz_hub_sq *
            crich_no;
        RowVector3r incdec = terms * coeffs;
        for (int i = 0; i < wind_comps; ++i) { empirical_coeffs.decrements[i] = incdec(i); }

        const real_t cu_hub = std::max(u_hub, 2.0_r);
        auto& bu = empirical_coeffs.offsets[u_comp];
        auto& bv = empirical_coeffs.offsets[v_comp];
        auto& bw = empirical_coeffs.offsets[w_comp];
        switch (get_rich_no_cat(rich_no)) {
        case 0: {
            bu = -2.524e-05_r + 0.002122544_r / cu_hub;
            bv = 0.004367773_r * std::pow(cu_hub, -1.14945936_r);
            bw = 0.031284497_r * std::pow(cu_hub, -0.72509517_r);
            break;
        }
        case 1: {
            bu = 0.003320615_r * std::pow(cu_hub, -1.18592214_r);
            bv = 0.005402681_r * std::pow(cu_hub, -0.98637053_r);
            bw = 0.091649927_r * std::pow(cu_hub, -1.48835650_r);
            break;
        }
        case 2: {
            bu = 0.002387997_r * std::pow(cu_hub, -0.85956868_r);
            bv = 0.009481901_r * std::pow(cu_hub, -1.02518835_r);
            bw = 0.052147706_r * std::pow(cu_hub, -0.88949864_r);
            break;
        }
        case 3: {
            bu = 0.002870978_r * std::pow(cu_hub, -1.07398490_r);
            bv = 0.002435238_r * std::pow(cu_hub, -0.68685045_r);
            bw = 0.125356016_r * std::pow(cu_hub, -1.34791890_r);
            break;
        }
        case 4: {
            bu = 0.003545043_r * std::pow(cu_hub, -1.03669585_r);
            bv = 0.003996215_r * std::pow(cu_hub, -0.95313438_r);
            bw = 0.125103070_r * std::pow(cu_hub, -1.02886635_r);
            break;
        }
        default: { break; }
        }

        return empirical_coeffs;
    }

    inline CohDecOffset cal_wf_upw_coh_coeffs(const real_t z_hub, const real_t u_hub, const real_t rich_no)
    {
        CohDecOffset empirical_coeffs{};
        const real_t cz_hub = std::clamp(z_hub, 5.0_r, 35.0_r);
        real_t crich_no; // "c" for clamped
        const int u_bin = get_u_bin(u_hub);
        MatrixX2r coeffs(10, 2);

        switch (u_bin) {
        case 0:
        case 1:
        case 2: {
            // u_hub <= 8
            crich_no = std::clamp(rich_no, -0.5_r, 0.15_r);
            coeffs.col(0) << 1.6715E+01, -3.8639E-01, 7.1817E+00, 1.5550E-03, -1.4293E+00,
                -2.0350E-01, 8.5532E-06, -3.4710E+00, -1.9743E-02, -3.9949E-04;
            coeffs.col(1) << 8.4145E+00, -4.7610E-02, 3.9097E+00, -7.1412E-04, 1.8295E+01,
                2.2583E-01, -1.6965E-05, 2.0769E+01, -9.1670E-02, -8.0300E-03;
            break;
        }
        case 3: {
            // 8 < u_hub <= 10
            crich_no = std::clamp(rich_no, -0.5_r, 0.15_r);
            coeffs.col(0) << 1.5432E+01, -2.1254E-01, 5.3075E+00, -2.9928E-03, 2.1647E+00,
                1.1787E-02, 6.7458E-05, -9.0445E-01, -7.5941E-02, -4.7053E-03;
            coeffs.col(1) << 7.5921E+00, 3.3520E-02, 1.2231E+01, -7.0018E-03, 6.0889E+01,
                2.1810E-01, 1.1718E-04, 7.7287E+01, -1.3828E-01, -9.6568E-03;
            break;
        }
        case 4: {
            // 10 < u_hub <= 12
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.3539E+01, -8.4892E-02, -1.9237E+00, -1.1485E-03, -4.0840E-01,
                3.0956E-01, 2.4048E-05, -1.1523E+00, 9.6877E-03, -4.0606E-03;
            coeffs.col(1) << 7.7451E+00, -1.3818E-01, -9.5197E-01, 3.9610E-03, 8.3255E-01,
                7.2166E-02, -4.5012E-05, -2.0948E-01, -2.1400E-02, -2.9788E-04;
            break;
        }
        case 5: {
            // 12 < u_hub <= 14
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.2857E+01, -7.9408E-03, -1.5310E+00, -4.1077E-03, 1.0496E+00,
                1.9473E-01, 7.2808E-05, 1.8380E-01, -1.6559E-02, -2.0872E-03;
            coeffs.col(1) << 7.2452E+00, -6.2662E-02, -2.4865E+00, 3.2123E-03, -1.0281E-01,
                1.9698E-01, -7.5745E-05, -1.1637E+00, -4.6458E-02, -2.7037E-03;
            break;
        }
        case 6: {
            // 14 < u_hub <= 16
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.4646E+01, -1.5023E-01, -9.7543E-01, -3.5607E-03, 4.8663E+00,
                -9.4360E-03, 1.4932E-04, 5.9503E+00, 7.4028E-02, 5.2698E-03;
            coeffs.col(1) << 1.0133E+01, -3.1417E-01, 2.5400E+00, 6.6777E-03, 3.0790E+00,
                -2.5801E-01, -4.9501E-05, 2.8879E+00, -1.6722E-02, 4.8297E-03;
            break;
        }
        case 7: {
            // 16 < u_hub <= 18
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.5282E+01, -2.7642E-01, 2.5903E+00, 9.8716E-03, 5.9314E-01,
                -4.2790E-01, -1.6474E-04, -7.0065E-01, -3.2694E-02, 2.4583E-03;
            coeffs.col(1) << 1.2464E+01, -3.4306E-01, 3.6261E+00, 5.8254E-03, 2.2592E+00,
                -1.1498E-01, -6.6196E-05, 1.3610E+00, -1.3345E-02, 1.0932E-03;
            break;
        }
        case 8: {
            // 18 < u_hub <= 20
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.5059E+01, -8.0478E-02, 8.7088E+00, -1.7854E-03, 3.9922E+00,
                -6.0268E-01, 4.3906E-05, 3.3463E+00, -6.6490E-02, 1.2290E-02;
            coeffs.col(1) << 1.0672E+01, -2.8104E-01, 7.8021E+00, 6.6360E-03, 2.4345E+00,
                -4.9103E-01, -8.3745E-05, 4.4084E-01, -9.2432E-02, 8.3096E-03;
            break;
        }
        default: {
            // 20 < u_hub
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.8592E+01, 1.3888E-01, 1.6732E+01, -1.1880E-02, 2.3622E+01,
                6.8199E-01, 7.3664E-05, 4.1289E+00, -3.8604E-01, -3.0381E-02;
            coeffs.col(1) << 7.7137E+00, 1.2732E-01, 1.3477E+01, 1.9164E-03, 3.7133E+01,
                3.8975E-01, -2.2818E-04, 1.8816E+01, -7.5304E-01, -2.1856E-02;
            break;
        }
        }

        const real_t cz_hub_sq = cz_hub * cz_hub;
        const real_t cz_hub_cb = cz_hub * cz_hub_sq;
        const real_t crich_no_sq = crich_no * crich_no;
        const real_t crich_no_cb = crich_no * crich_no_sq;
        RowVectorXr terms(10);
        terms << 1.0, cz_hub, crich_no, cz_hub_sq, crich_no_sq, cz_hub * crich_no, cz_hub_cb, crich_no_cb, cz_hub * crich_no_sq, cz_hub_sq *
            crich_no;
        RowVector2r incdec = terms * coeffs;
        empirical_coeffs.decrements[u_comp] = incdec[u_comp];
        empirical_coeffs.decrements[v_comp] = incdec[v_comp];
        empirical_coeffs.decrements[w_comp] = 0.4_r * incdec[u_comp];

        const real_t cu_hub = std::max(u_hub, 3.0_r);
        empirical_coeffs.offsets[u_comp] = 0.000448295_r + 0.002502915_r / cu_hub;
        empirical_coeffs.offsets[v_comp] = 0.001539069_r + 0.005954785_r / cu_hub;
        empirical_coeffs.offsets[w_comp] = 10.0_r * empirical_coeffs.offsets[u_comp];
        return empirical_coeffs;
    }

    inline CohDecOffset cal_wf_dw_coh_coeffs(const real_t z_hub, const real_t u_hub, const real_t rich_no)
    {
        CohDecOffset empirical_coeffs{};
        const real_t cz_hub = std::clamp(z_hub, 5.0_r, 35.0_r);
        real_t crich_no; // "c" for clamped
        const int u_bin = get_u_bin(u_hub);
        MatrixX2r coeffs(10, 2);

        switch (u_bin) {
        case 0:
        case 1:
        case 2: {
            // u_hub <= 8
            crich_no = std::clamp(rich_no, -0.5_r, 0.15_r);
            coeffs.col(0) << 1.0310E+01, -6.4824E-03, -1.3258E+00, -2.7238E-03, -6.8515E+00,
                3.1602E-02, 5.5982E-05, -8.4777E+00, 2.1506E-02, 4.9745E-04;
            coeffs.col(1) << 6.9491E+00, -1.3378E-01, 1.7961E-01, -4.9439E-04, -1.8140E+00,
                -4.2321E-02, 4.4962E-05, -3.6939E+00, -8.9465E-03, 4.7867E-04;
            break;
        }
        case 3: {
            // 8 < u_hub <= 10
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 9.7420E+00, 6.1610E-02, 5.6636E-02, -5.5949E-03, -1.3014E+00,
                2.0655E-01, 8.9989E-05, -1.9837E+00, 5.4957E-03, -3.5496E-03;
            coeffs.col(1) << 7.1063E+00, -1.7021E-01, 1.2560E+00, -4.2616E-04, 9.0937E-01,
                -1.3022E-01, 4.7976E-05, 2.1302E-01, -4.3159E-04, 1.5443E-03;
            break;
        }
        case 4: {
            // 10 < u_hub <= 12
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.0869E+01, -9.1393E-03, -1.1695E+00, -3.3725E-03, 3.2199E-01,
                7.2692E-02, 7.0565E-05, 6.9573E-01, 2.5360E-02, 1.0187E-03;
            coeffs.col(1) << 6.9882E+00, -1.3517E-01, -3.0492E-01, -4.6775E-04, 4.6897E-01,
                -2.0102E-03, 3.3908E-05, 1.4604E-02, 1.1729E-02, -6.2775E-05;
            break;
        }
        case 5: {
            // 12 < u_hub <= 14
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.1105E+01, 5.3789E-02, -9.4253E-02, -5.4203E-03, -1.0114E+00,
                1.1421E-01, 7.6110E-05, -1.2654E+00, 1.5121E-02, -2.9055E-03;
            coeffs.col(1) << 7.5741E+00, -8.3945E-02, 3.7020E+00, -6.0317E-03, 3.1339E-01,
                -2.1921E-01, 1.5598E-04, 6.2478E-01, 5.9490E-02, 3.4785E-03;
            break;
        }
        default: {
            // 14 < u_hub
            crich_no = std::clamp(rich_no, -0.5_r, 0.05_r);
            coeffs.col(0) << 1.2256E+01, 2.0131E-02, 1.9465E+00, -7.6608E-03, 1.5031E+00,
                -1.0916E-01, 1.3634E-04, 1.3451E+00, -1.6458E-02, 3.8312E-03;
            coeffs.col(1) << 7.7749E+00, -2.2712E-01, 1.3675E+00, 6.7944E-03, 4.2033E-02,
                -6.8887E-02, -9.6117E-05, -1.5526E+00, -2.2357E-02, -1.5311E-03;
            break;
        }
        }

        const real_t cz_hub_sq = cz_hub * cz_hub;
        const real_t cz_hub_cb = cz_hub * cz_hub_sq;
        const real_t crich_no_sq = crich_no * crich_no;
        const real_t crich_no_cb = crich_no * crich_no_sq;
        RowVectorXr terms(10);
        terms << 1.0, cz_hub, crich_no, cz_hub_sq, crich_no_sq, cz_hub * crich_no, cz_hub_cb, crich_no_cb, cz_hub * crich_no_sq, cz_hub_sq *
            crich_no;
        RowVector2r incdec = terms * coeffs;
        empirical_coeffs.decrements[u_comp] = incdec[u_comp];
        empirical_coeffs.decrements[v_comp] = incdec[v_comp];
        empirical_coeffs.decrements[w_comp] = 0.4_r * incdec[u_comp];

        const real_t cu_hub = std::max(u_hub, 3.0_r);
        empirical_coeffs.offsets[u_comp] = 4.49289e-05_r + 0.004933460_r / cu_hub;
        empirical_coeffs.offsets[v_comp] = 0.00158053_r + 0.014268899_r / cu_hub;
        empirical_coeffs.offsets[w_comp] = 10.0_r * empirical_coeffs.offsets[u_comp];
        return empirical_coeffs;
    }
}

#endif // VENTUSGEN_RESOLVER_EMPIRICAL_H
