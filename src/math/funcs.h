// Some useful math functions.

#ifndef VENTUSGEN_MATH_MATH_FUNCS_H
#define VENTUSGEN_MATH_MATH_FUNCS_H

#include <algorithm>
#include <cassert>

#include "../core/aliases.h"
#include "../core/concepts.h"
#include "../core/constants.h"

namespace ventusgen {
    // first_n_primes_trial and psf are directly translated from original TurbSim by AI, with some modifications.
    inline std::vector<int> first_n_primes_trial(const int n)
    {
        std::vector<int> primes;
        if (n <= 0) return primes;
        primes.reserve(n);
        primes.push_back(2);

        for (int candidate = 3; primes.size() < n; candidate += 2) {
            bool is_prime = true;
            for (const int p : primes) {
                if (p * p > candidate) break;
                if (candidate % p == 0) {
                    is_prime = false;
                    break;
                }
            }
            if (is_prime) primes.push_back(candidate);
        }
        return primes;
    }

    inline int64 psf(const int64 n_psf, const int num_primes = 9, const bool subtract = true)
    {
        const int sign = subtract ? -1 : 1;
        int64 res = n_psf;
        const auto primes = first_n_primes_trial(num_primes);
        std::vector<int8_t> divides_n1(num_primes);
        int64 npr, ntr, np, nt;

        while (true) {
            ntr = res;
            for (int ipr = 0; ipr < num_primes; ipr++) {
                if (divides_n1[ipr]) { divides_n1[ipr] = 0; }
                else {
                    npr = primes[ipr];
                    while (true) {
                        nt = ntr / npr;
                        np = nt * npr;
                        if (np != ntr) { break; }
                        ntr = nt;
                        divides_n1[ipr] = 1;
                    }
                    if (ntr == 1) { return res; }
                }
            }
            res += sign;
        }
    }

    template <int A, int B>
    consteval int static_gcd()
    {
        if constexpr (B == 0) return A;
        else return static_gcd<B, A % B>();
    }

    consteval int static_log2(int n) {
        return n <= 1 ? 0 : 1 + static_log2(n / 2);
    }
    // Recursively process the fractional part with a 2^K denominator
    template <int Rem, int K>
    constexpr auto pow_frac_2k_impl(real_t base, real_t result = 1.0_r) {
        if constexpr (Rem == 0) {
            return result;
        }
        else if constexpr (K == 1) {
            // Last bit (1/2)
            if constexpr (Rem == 1) {
                return result * base;
            } else {
                return result;
            }
        }
        else {
            // Extract the most significant bit (MSB)
            constexpr int msb = 1 << (K - 1);
            if constexpr (Rem >= msb) {
                // Current bit is 1: multiply into result and pass sqrt(base) to the next level
                return pow_frac_2k_impl<Rem - msb, K - 1>(std::sqrt(base), result * base);
            } else {
                // Current bit is 0: do not multiply, only pass sqrt(base) to the next level
                return pow_frac_2k_impl<Rem, K - 1>(std::sqrt(base), result);
            }
        }
    }

    static float my_cbrt(float x) {
        if (x == 0.0f) return x;

        const bool is_subnormal = x < 1.17549435e-38f;
        if (is_subnormal) x *= 1.2599210498948732e+27f;

        uint32_t u;
        std::memcpy(&u, &x, sizeof(u));
        const uint32_t new_u = (u / 3) + 0x2A51793Fu;

        float y;
        std::memcpy(&y, &new_u, sizeof(y));

        constexpr float one_third = 1.0f / 3.0f;
        y = (2.0f * y + x / (y * y)) * one_third;
        y = (2.0f * y + x / (y * y)) * one_third;
        y = (2.0f * y + x / (y * y)) * one_third;

        if (is_subnormal) y *= 7.450580596923828e-9f;

        return y;
    }

    static double my_cbrt(double x) {
        // Handle special values: 0, infinity, NaN
        if (x == 0.0) return x;

        // Handle subnormal numbers by scaling them into the normal range
        const bool is_subnormal = x < 2.2250738585072014e-308; // 2^-1022
        if (is_subnormal) {
            x *= 1.2379400392853803e+27;
        }

        // Bit manipulation: treat double as a 64-bit integer
        uint64_t u;
        std::memcpy(&u, &x, sizeof(u));

        // Magic number (a common approximation, can be fine-tuned)
        constexpr uint64_t magic = 0x2A9F84A5B901A207ULL;
        const uint64_t new_u = (u / 3) + magic;

        double y;
        std::memcpy(&y, &new_u, sizeof(y));

        // Newton iterations for cube root (form: y = (2y + x/(y*y)) / 3)
        constexpr double one_third = 1.0 / 3.0;
        y = (2.0 * y + x / (y * y)) * one_third;
        y = (2.0 * y + x / (y * y)) * one_third;
        y = (2.0 * y + x / (y * y)) * one_third;
        y = (2.0 * y + x / (y * y)) * one_third;

        // If the original number was subnormal, restore the scaling
        if (is_subnormal) {
            y *= 9.313225746154785e-10; // approximately 2^-90
        }

        return y;
    }

    template <int Num, int Den = 1, int TwoKDepth = 4>
    constexpr auto pow_comp(real_t x)
    {
        assert(x >= 0);
        assert(Den != 0);
        if (x == 0.0) return x;

        constexpr int actual_num = (Den < 0) ? -Num : Num;
        constexpr int actual_den = (Den < 0) ? -Den : Den;

        constexpr int abs_num = (actual_num < 0 ? -actual_num : actual_num);
        constexpr int g = static_gcd<abs_num, actual_den>(); // assume static_gcd only accepts positive numbers
        constexpr int r_num = actual_num / g;
        constexpr int r_den = actual_den / g;

        if constexpr (r_num < 0) { return static_cast<real_t>(1) / pow_comp<-r_num, r_den>(x); }
        else if constexpr (r_num == 0) { return static_cast<real_t>(1); }
        else if constexpr (r_den == 1) {
            if constexpr (r_num == 1) { return x; }
            else if constexpr (r_num % 2 == 0) {
                const auto half = pow_comp<r_num / 2, 1>(x);
                return half * half;
            }
            else { return x * pow_comp<r_num - 1, 1>(x); }
        }
        else {
            constexpr int int_part = r_num / r_den;
            constexpr int rem_num = r_num % r_den;
            real_t int_result = 1;
            if constexpr (int_part > 0) { int_result = pow_comp<int_part, 1>(x); }
            real_t frac_result = 1;
            if constexpr (rem_num > 0) {
                if constexpr ((r_den > 0) && ((r_den & (r_den - 1)) == 0)) {
                    if constexpr(constexpr int K = static_log2(r_den); K <= TwoKDepth) {
                        frac_result = pow_frac_2k_impl<rem_num, K>(std::sqrt(x));
                    } else {
                        frac_result = std::pow(x, static_cast<real_t>(rem_num) / r_den);
                    }
                }

                else if constexpr (r_den == 3 && rem_num == 1) { frac_result = my_cbrt(x); }
                else if constexpr (r_den == 3 && rem_num == 2) {
                    const real_t cbrt_x = my_cbrt(x);
                    frac_result = cbrt_x * cbrt_x;
                }
                else if constexpr (r_den == 6 && rem_num == 1) { frac_result = std::sqrt(my_cbrt(x)); }
                else if constexpr (r_den == 6 && rem_num == 5) { frac_result = std::sqrt(x) * my_cbrt(x); }
                else { frac_result = std::pow(x, static_cast<real_t>(rem_num) / r_den); }
            }
            return int_result * frac_result;
        }
    }

    inline auto pow_5_3(const auto& x)
    {
        using Derived = std::decay_t<decltype(x)>;
        if constexpr (Derived::IsVectorAtCompileTime) {
            const ArrayXr arr = x.array();
            return (arr * (arr * arr).cbrt()).matrix().eval();
        }
        else {
            const ArrayXXr arr = x.array();
            return (arr * (arr * arr).cbrt()).matrix().eval();
        }
    }

    inline auto pow_2_3(const auto& x)
    {
        using Derived = std::decay_t<decltype(x)>;
        if constexpr (Derived::IsVectorAtCompileTime) {
            const ArrayXr arr = x.array();
            return (arr * arr).cbrt().matrix().eval();
        }
        else {
            const ArrayXXr arr = x.array();
            return (arr * arr).cbrt().matrix().eval();
        }
    }

    inline auto pow_3_2(const auto& x)
    {
        using Derived = std::decay_t<decltype(x)>;
        if constexpr (Derived::IsVectorAtCompileTime) {
            const ArrayXr arr = x.array();
            return (arr * arr.sqrt()).matrix().eval();
        }
        else {
            const ArrayXXr arr = x.array();
            return (arr * arr.sqrt()).matrix().eval();
        }
    }

    inline real_t norm_pdf(const real_t x, const real_t mu, const real_t sigma)
    {
        constexpr real_t sqrt_2pi = 2.50662827_r;
        return (1.0_r / (sqrt_2pi * sigma)) *
            std::exp(-0.5_r * ((x - mu) / sigma) * ((x - mu) / sigma));
    }

    inline real_t norm_cdf(const real_t x, const real_t mu, const real_t sigma)
    {
        constexpr real_t sqrt2 = std::numbers::sqrt2;
        return 0.5_r * (1.0_r + std::erf((x - mu) / (sqrt2 * sigma)));
    }

    inline real_t sigmoid(const real_t x, const real_t loc, const real_t scale) { return 1.0_r / (1.0_r + std::exp(-(x - loc) / scale)); }

    inline real_t biexponential_decay(const real_t x, const real_t amp1, const real_t tau1,
                                      const real_t amp2, const real_t tau2) { return amp1 * std::exp(-x / tau1) + amp2 * std::exp(-x / tau2); }

    inline real_t logistic_pulse(const real_t x, const real_t loc, const real_t scale, const real_t width)
    {
        const real_t dx = x - loc;
        const real_t half_w = width / 2.0_r;
        const real_t rise = 1.0_r / (1.0_r + std::exp(-(dx + half_w) / scale));
        const real_t fall = 1.0_r / (1.0_r + std::exp((dx - half_w) / scale));
        return rise * fall;
    }

    template <Numeric T>
    T sinc(const T x)
    {
        if (x == 0.0) return 1.0;
        return std::sin(x) / x;
    }

    template <Numeric T>
    T sinc_sq(const T x)
    {
        if (x == 0.0) return 1.0;
        const auto sinc1 = sinc(x);
        return sinc1 * sinc1;
    }
}

#endif // VENTUSGEN_MATH_MATH_FUNCS_H
