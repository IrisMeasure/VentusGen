//
// Ranlux: C++ RANLUX random number generator with fill_uniform, next_bits24, next_u32, next, and RLuxGo.
// The implementation in this file was migrated from the original TurbSim.

#ifndef VENTUSGEN_RNG_RANLUX_H
#define VENTUSGEN_RNG_RANLUX_H

#include <span>
#include "../core/aliases.h"

namespace ventusgen {
    class Ranlux
    {
    private:
        // Match Fortran parameters
        static constexpr int NSeeds = 25;
        static constexpr int MaxLev = 4;
        static constexpr int LxDflt = 3;
        static constexpr int IGiga = 1000000000;
        static constexpr int JSDFlt = 314159265;
        static constexpr int ITwo24 = 16777216; // 2^24
        static constexpr int ICons = 2147483563;

        static constexpr real_t TwoP12 = 4096.0_r;
        // Fortran: integer, parameter :: Next(NSeeds - 1) = (/ NSeeds - 1, (I_ranLux, I_ranLux = 1, NSeeds - 2) /)
        // Corresponds to 0-based: 23, 0, 1, ..., 22
        static constexpr int Next[24] = {23, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22};
        static constexpr int NDSkip[5] = {0, 24, 73, 199, 365};

        // Module internal state variables
        int I24 = 23; // Fortran initializes to NSeeds-1 = 24; C++ 0-based is 23
        int J24 = 9; // Fortran initializes to 10; C++ 0-based is 9
        int In24 = 0;
        int Kount = 0;
        int LuxLev = LxDflt;
        int MKount = 0;
        int NSkip = 0;
        int InSeed = 0;
        real_t Carry = 0.0;
        real_t Seeds[24] = {0.0};
        real_t TwoM24 = 0.0;
        real_t TwoM12 = 0.0;
        bool NotYet = true;
        real_t Uni = 0.0;
        char RanLux_str[300] = {0};

        // Private core generator, corresponding to Fortran's RCarry
        real_t RCarry(const int N)
        {
            for (int Many = 1; Many <= N; ++Many) {
                Uni = Seeds[J24] - Seeds[I24] - Carry;
                if (Uni < 0.0_r) {
                    Uni = Uni + 1.0_r;
                    Carry = TwoM24;
                }
                else { Carry = 0.0_r; }
                Seeds[I24] = Uni;
                I24 = Next[I24];
                J24 = Next[J24];
            }
            return Uni;
        }

    public:
        // Default constructor
        Ranlux() { NSkip = NDSkip[LuxLev]; }

        explicit Ranlux(const std::uint64_t seed)
        {
            const std::uint64_t abs_seed = (seed >> 63) ? -seed : seed;
            const auto i32_seed = static_cast<std::int32_t>(abs_seed & 0x7FFFFFFFULL);
            RLuxGo(LxDflt, i32_seed);
        }

        // Corresponds to subroutine RanLux (RVec)
        void fill_uniform(real_t* RVec, const int64 LEnv)
        {
            if (NotYet) {
                NotYet = false;
                int JSeed = JSDFlt;
                InSeed = JSeed;
                LuxLev = LxDflt;
                NSkip = NDSkip[LuxLev];
                In24 = 0;
                Kount = 0;
                MKount = 0;

                TwoM24 = 1.0_r;
                int ISeeds[24];
                for (int I = 0; I < 24; ++I) {
                    TwoM24 = TwoM24 * 0.5_r;
                    int K = JSeed / 53668;
                    JSeed = 40014 * (JSeed - K * 53668) - K * 12211;
                    if (JSeed < 0) JSeed += ICons;
                    ISeeds[I] = JSeed % ITwo24;
                }
                TwoM12 = TwoM24 * TwoP12;
                for (int I = 0; I < 24; ++I) { Seeds[I] = static_cast<real_t>(ISeeds[I]) * TwoM24; }
                I24 = 23; // NSeeds - 1 (0-based)
                J24 = 9; // 10 (0-based)
                Carry = (Seeds[23] == 0.0_r) ? TwoM24 : 0.0_r;
            }

            const real_t tmpTwoM24Seed = TwoM24 * Seeds[J24];
            const real_t tmpTwoM24 = TwoM24 * TwoM24;

            for (int IVec = 0; IVec < LEnv; ++IVec) {
                RVec[IVec] = RCarry(1);
                In24++;
                if (In24 == 24) {
                    // NSeeds - 1
                    In24 = 0;
                    Kount += NSkip;
                    Uni = RCarry(NSkip);
                }
                if (RVec[IVec] < TwoM12) RVec[IVec] = RVec[IVec] + tmpTwoM24Seed;
                if (RVec[IVec] == 0.0_r) RVec[IVec] = tmpTwoM24;
            }

            Kount += LEnv;
            if (Kount >= IGiga) {
                MKount++;
                Kount -= IGiga;
            }
        }

        void fill_uniform(ventusgen::VectorXr& RVec)
        {
            if (RVec.size() == 0) return;
            fill_uniform(RVec.data(), static_cast<int>(RVec.size()));
        }

        void fill_uniform(std::span<real_t> arr)
        {
            if (!arr.empty()) {
                fill_uniform(arr.data(), static_cast<int64>(arr.size()));
            }
        }

        uint32_t next_bits24() {
            real_t u;
            fill_uniform(&u, 1);
            if (u >= 1.0) u = 1.0 - std::numeric_limits<real_t>::epsilon();
            return static_cast<uint32_t>(u * 16777216.0) & 0xFFFFFF; // 2^24 = 16777216
        }
        // Generate a 32-bit random integer
        uint32_t next_u32() {
            const uint32_t hi = next_bits24();
            const uint32_t lo = next_bits24();
            return (hi << 8) ^ lo;   // hi provides the high 24 bits, lo fills the low 8 bits
        }
        // Generate a 64-bit random integer
        uint64_t next() {
            const uint64_t hi = next_u32();
            const uint64_t lo = next_u32();
            return (hi << 32) ^ lo;
        }

        // Corresponds to subroutine RLuxGo (Lux, Int, K1, K2)
        void RLuxGo(const int Lux, const int IntSeed, const int K1 = 0, const int K2 = 0)
        {
            if (Lux < 0) { LuxLev = LxDflt; }
            else if (Lux <= MaxLev) { LuxLev = Lux; }
            else if (Lux < 24 || Lux > 2000) {
                // NSeeds - 1 = 24
                LuxLev = MaxLev;
            }
            else {
                LuxLev = Lux;
                for (int ILx = 0; ILx <= MaxLev; ++ILx) { if (Lux == NDSkip[ILx] + 24) { LuxLev = ILx; } }
            }

            if (LuxLev <= MaxLev) { NSkip = NDSkip[LuxLev]; }
            else { NSkip = LuxLev - 24; }

            In24 = 0;
            int JSeed = (IntSeed > 0) ? IntSeed : JSDFlt;

            InSeed = JSeed;
            NotYet = false;

            TwoM24 = 1.0_r;
            int ISeeds[24];
            for (int I = 0; I < 24; ++I) {
                TwoM24 = TwoM24 * 0.5_r;
                int K = JSeed / 53668;
                JSeed = 40014 * (JSeed - K * 53668) - K * 12211;
                if (JSeed < 0) JSeed += ICons;
                ISeeds[I] = JSeed % ITwo24;
            }
            TwoM12 = TwoM24 * TwoP12;
            for (int I = 0; I < 24; ++I) { Seeds[I] = static_cast<real_t>(ISeeds[I]) * TwoM24; }
            I24 = 23;
            J24 = 9;
            Carry = (Seeds[23] == 0.0_r) ? TwoM24 : 0.0_r;

            Kount = (K1 < 0) ? -K1 : K1;
            MKount = (K2 < 0) ? -K2 : K2;

            if (Kount + MKount != 0) {
                for (int IOuter = 1; IOuter <= MKount + 1; ++IOuter) { Uni = RCarry((IOuter == MKount + 1) ? Kount : IGiga); }
                In24 = Kount % (NSkip + 24);
                if (MKount > 0) {
                    long long IZip = static_cast<long long>(IGiga) % (NSkip + 24);
                    long long IZip2 = static_cast<long long>(MKount) * IZip + In24;
                    In24 = static_cast<int>(IZip2 % (NSkip + 24));
                }
                if (In24 < 1 || In24 >= 24) { In24 = 0; }
            }
        }
    };
}

#endif // VENTUSGEN_RNG_RANLUX_H
