//
// Xoshiro256pp random number generator: next, fill_uniform, jump, and long_jump.

#ifndef VENTUSGEN_RNG_XOSHIRO256PP_H
#define VENTUSGEN_RNG_XOSHIRO256PP_H

#include <cstdint>
#include <chrono>
#include <span>

#include "../core/aliases.h"

namespace ventusgen {
    class Xoshiro256pp
    {
    public:
        // Initialize with a 64-bit seed (internally expanded to 4 states using SplitMix64)
        explicit Xoshiro256pp(const std::uint64_t seed) { init(seed); }

        // Default constructor (uses time as the seed)
        Xoshiro256pp() : Xoshiro256pp(seed_from_time()) {}

        static std::uint64_t seed_from_time()
        {
            const auto now = std::chrono::high_resolution_clock::now();
            const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
            return static_cast<std::uint64_t>(ns);
        }

        // Generate the next 64-bit random integer
        std::uint64_t next()
        {
            const std::uint64_t result = rotl(s[0] + s[3], 23) + s[0];
            const std::uint64_t t = s[1] << 17;

            s[2] ^= s[0];
            s[3] ^= s[1];
            s[1] ^= s[2];
            s[0] ^= s[3];

            s[2] ^= t;
            s[3] = rotl(s[3], 45);

            return result;
        }

        // Fill a single-precision float array, each element uniformly distributed in [0,1)
        void fill_uniform(float* arr, const int64 n)
        {
            for (int64 i = 0; i < n; ++i) {
                std::uint64_t v = next();
                v >>= 40; // Keep the high 24 bits
                arr[i] = static_cast<float>(v) * NORM_24;
            }
        }

        // Fill a double-precision float array, each element uniformly distributed in [0,1)
        void fill_uniform(double* arr, const int64 n)
        {
            for (int64 i = 0; i < n; ++i) {
                std::uint64_t v = next();
                v >>= 11; // Keep the high 53 bits
                arr[i] = static_cast<double>(v) * NORM_53;
            }
        }

        void fill_uniform(std::span<real_t> arr)
        {
            for (real_t& elem : arr) {
                std::uint64_t v = next();
                if constexpr (std::is_same_v<real_t, float>) {
                    v >>= 40; // Keep the high 24 bits
                    elem = static_cast<float>(v) * NORM_24;
                }
                else if constexpr (std::is_same_v<real_t, double>) {
                    v >>= 11; // Keep the high 53 bits
                    elem = static_cast<double>(v) * NORM_53;
                }
            }
        }

        // Fill a double-precision float array, each element uniformly distributed in [0,1)
        void fill_uniform(ventusgen::VectorXr& vec)
        {
            fill_uniform(vec.data(), vec.size());
        }

        // Advance by 2^128 steps (skip a large block of the sequence)
        void jump()
        {
            static constexpr std::uint64_t JUMP[4] = {
                0x180ec6d33cfd0abaULL,
                0xd5a61266f0c9392cULL,
                0xa9582618e03fc9aaULL,
                0x39abdc4529b1661cULL
            };

            std::uint64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
            for (int i = 0; i < 4; ++i) {
                for (int b = 0; b < 64; ++b) {
                    if (JUMP[i] & (1ULL << b)) {
                        s0 ^= s[0];
                        s1 ^= s[1];
                        s2 ^= s[2];
                        s3 ^= s[3];
                    }
                    next(); // Consume one random number and advance the state
                }
            }
            s[0] = s0;
            s[1] = s1;
            s[2] = s2;
            s[3] = s3;
        }

        // Advance by 2^192 steps (a longer jump)
        void long_jump()
        {
            static constexpr std::uint64_t LONG_JUMP[4] = {
                0x76e15d3efefdcbbfULL,
                0xc5004e441c522fb3ULL,
                0x77710069854ee241ULL,
                0x39109bb02acbe635ULL
            };

            std::uint64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
            for (int i = 0; i < 4; ++i) {
                for (int b = 0; b < 64; ++b) {
                    if (LONG_JUMP[i] & (1ULL << b)) {
                        s0 ^= s[0];
                        s1 ^= s[1];
                        s2 ^= s[2];
                        s3 ^= s[3];
                    }
                    next();
                }
            }
            s[0] = s0;
            s[1] = s1;
            s[2] = s2;
            s[3] = s3;
        }

    private:
        std::uint64_t s[4] {}; // Internal state

        // Rotate left (64-bit)
        static std::uint64_t rotl(const std::uint64_t x, const int k) { return (x << k) | (x >> (64 - k)); }

        // Initialize: generate 4 state values from a single seed using SplitMix64
        void init(const std::uint64_t seed)
        {
            volatile std::uint64_t z = seed;
            for (int i = 0; i < 4; ++i) {
                z = splitmix64(z);
                s[i] = z;
            }
        }

        static std::uint64_t splitmix64(std::uint64_t x)
        {
            constexpr std::uint64_t splitmix_c1 = 0x9e3779b97f4a7c15ULL;
            constexpr std::uint64_t splitmix_c2 = 0xbf58476d1ce4e5b9ULL;
            constexpr std::uint64_t splitmix_c3 = 0x94d049bb133111ebULL;

            x += splitmix_c1;
            x = (x ^ (x >> 30)) * splitmix_c2;
            x = (x ^ (x >> 27)) * splitmix_c3;
            x = x ^ (x >> 31);
            return x;
        }

        static constexpr double NORM_53 = 1.1102230246251565e-16; // 2^-53
        static constexpr float NORM_24 = 5.9604645e-8f; // 2^-24
    };
}
#endif // VENTUSGEN_RNG_XOSHIRO256PP_H
