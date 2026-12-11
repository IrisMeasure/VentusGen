//
// CUDA math utilities for TurbSim: real2 alias, Complex, Vec3cr, Vec3r, Mat3r, adaptive quadrature.

#ifndef VENTUSGEN_MATH_UTILS_CUH
#define VENTUSGEN_MATH_UTILS_CUH

#include "../core/aliases.h"
#include "../core/constants.h"
#include "../math/integral.h"

#include <cuda_runtime.h>

namespace ventusgen::cuda {
#ifdef USE_DOUBLE
    using real2 = double2;
#else
    using real2 = float2;
#endif

    __host__ __device__ static real2 make_real2(const real_t x, const real_t y)
    {
#ifdef USE_DOUBLE
        return make_double2(x, y);
#else
        return make_float2(x, y);
#endif
    }

    struct Complex
    {
        real_t re, im;

        __host__ __device__ __forceinline__
        Complex operator+(const Complex rhs) const { return {.re = re + rhs.re, .im = im + rhs.im}; }

        __host__ __device__ __forceinline__
        Complex operator*(const Complex rhs) const { return {.re = re * rhs.re - im * rhs.im, .im = re * rhs.im + im * rhs.re}; }

        __host__ __device__ __forceinline__
        Complex operator-(const Complex rhs) const { return {.re = re - rhs.re, .im = im - rhs.im}; }
    };

    __host__ __device__ __forceinline__
    Complex operator*(const real_t lhs, const Complex rhs) { return {.re = lhs * rhs.re, .im = lhs * rhs.im}; }

    __host__ __device__ __forceinline__
    Complex operator*(const Complex lhs, const real_t rhs) { return {.re = lhs.re * rhs, .im = lhs.im * rhs}; }

    struct Vec3cr
    {
        union
        {
            struct
            {
                Complex a0, a1, a2;
            } entry;

            Complex data[3];
        };

        __host__ __device__ __forceinline__
        Complex& operator[](const int i) { return data[i]; }

        __host__ __device__ __forceinline__
        Complex operator[](const int i) const { return data[i]; }
    };

    template <typename T>
    __host__ __device__ __forceinline__
    Vec3cr operator*(T lhs, const Vec3cr& rhs)
    {
        Vec3cr vec{};
        for (int i = 0; i < 3; i++) {
            vec[i].re = lhs * rhs[i].re;
            vec[i].im = lhs * rhs[i].im;
        }
        return vec;
    }

    template <typename T>
    __host__ __device__ __forceinline__
    Vec3cr operator*(const Vec3cr& lhs, T rhs)
    {
        Vec3cr vec{};
        for (int i = 0; i < 3; i++) {
            vec[i].re = lhs[i].re * rhs;
            vec[i].im = lhs[i].im * rhs;
        }
        return vec;
    }

    struct Vec3r
    {
        union
        {
            struct
            {
                real_t a0, a1, a2;
            } entry;

            real_t data[3];
        };

        __host__ __device__ __forceinline__
        real_t& operator[](const int i) { return data[i]; }

        __host__ __device__ __forceinline__
        real_t operator[](const int i) const { return data[i]; }
    };

    struct Mat3r
    {
        union
        {
            struct
            {
                real_t a00, a10, a20;
                real_t a01, a11, a21;
                real_t a02, a12, a22;
            } entry;

            real_t data[9];
        };

        __host__ __device__ __forceinline__
        real_t& operator[](const int i) { return data[i]; }

        __host__ __device__ __forceinline__
        real_t operator[](const int i) const { return data[i]; }

        __host__ __device__ __forceinline__
        Mat3r& operator+=(const Mat3r& mat)
        {
#pragma unroll
            for (int i = 0; i < 9; i++) { data[i] += mat[i]; }
            return *this;
        }

        __host__ __device__ __forceinline__
        Mat3r operator+(const Mat3r& rhs) const
        {
            Mat3r mat{};
#pragma unroll
            for (int i = 0; i < 9; i++) { mat.data[i] = data[i] + rhs.data[i]; }
            return mat;
        }

        __host__ __device__ __forceinline__
        Mat3r operator-(const Mat3r& rhs) const
        {
            Mat3r mat{};
#pragma unroll
            for (int i = 0; i < 9; i++) { mat.data[i] = data[i] - rhs.data[i]; }
            return mat;
        }

        __host__ __device__ __forceinline__
        real_t absmax_coeff() const
        {
            real_t maxVal = fabs(data[0]);
#pragma unroll
            for (int i = 1; i < 9; ++i) {
                maxVal = max(maxVal, fabs(data[i]));   // fabs is a single instruction on GPU (clears sign bit), no branch
            }
            return maxVal;
        }
    };

    __host__ __device__ __forceinline__
    Mat3r operator*(const real_t lhs, const Mat3r& rhs)
    {
        Mat3r mat{};
#pragma unroll
        for (int i = 0; i < 9; i++) { mat[i] = lhs * rhs[i]; }
        return mat;
    }

    __host__ __device__ __forceinline__
    Mat3r operator*(const Mat3r& lhs, const real_t rhs)
    {
        Mat3r mat{};
#pragma unroll
        for (int i = 0; i < 9; i++) { mat[i] = lhs[i] * rhs; }
        return mat;
    }

    __host__ __device__ __forceinline__
    Vec3cr make_vec3cr(const Complex c0, const Complex c1, const Complex c2)
    {
        Vec3cr v{};
        v.entry.a0 = c0;
        v.entry.a1 = c1;
        v.entry.a2 = c2;
        return v;
    }

    __host__ __device__ __forceinline__
    Mat3r make_mat3(
        real_t r0c0, real_t r0c1, real_t r0c2, // first row
        real_t r1c0, real_t r1c1, real_t r1c2, // second row
        real_t r2c0, real_t r2c1, real_t r2c2 // third row
    )
    {
        Mat3r mat{}; // initialized to 0, suppress Clang-Tidy warning

        // column 1 (a00, a10, a20)
        mat.entry.a00 = r0c0;
        mat.entry.a10 = r1c0;
        mat.entry.a20 = r2c0;

        // column 2 (a01, a11, a21)
        mat.entry.a01 = r0c1;
        mat.entry.a11 = r1c1;
        mat.entry.a21 = r2c1;

        // column 3 (a02, a12, a22)
        mat.entry.a02 = r0c2;
        mat.entry.a12 = r1c2;
        mat.entry.a22 = r2c2;

        return mat;
    }


    template <typename T>
    struct SimpsonRangeDevice
    {
        real_t a, m, b;
        T      fa, fm, fb;
        int    depth;
    };

    template <typename T, typename F, int STACK_CAP = 24>
    __host__ __device__ __forceinline__
    T adaptive_quadrature_device(F func, real_t a, real_t b,
                              real_t tol, int min_depth = 2, int max_depth = 20)
    {
        SimpsonRangeDevice<T> stack[STACK_CAP];      // resides in local memory, uses L1/L2, fast enough
        constexpr bool is_mat_obj = std::is_same_v<T, Mat3r>;


        int sp = 0;
        real_t m = 0.5f * (a + b);
        stack[sp++] = { a, m, b, func(a), func(m), func(b), 1 };
        T sum {};
        while (sp) {
            SimpsonRangeDevice<T> r = stack[--sp];                       // pop
            T I1 = (r.b - r.a) / 6.0f * (r.fa + 4.0f * r.fm + r.fb);
            real_t m1 = 0.5f * (r.a + r.m);
            real_t m3 = 0.5f * (r.m + r.b);
            T fm1 = func(m1);
            T fm3 = func(m3);
            T I2 = (r.b - r.a) / 12.0f *
                   (r.fa + 4.0f*fm1 + 2.0f*r.fm + 4.0f*fm3 + r.fb);
            real_t err {};
            if constexpr (is_mat_obj) {
                err = (I2 - I1).absmax_coeff();
            } else {
                err = std::abs(I2 - I1);
            }
            if (r.depth >= min_depth && err < 15.0f * tol) {
                sum = sum + I2;
            } else if (r.depth >= max_depth) {
                sum = sum + I2;                                    // reached max depth, accept it
            } else {
                stack[sp++] = { r.a, m1, r.m, r.fa, fm1, r.fm, r.depth + 1 };
                stack[sp++] = { r.m, m3, r.b, r.fm, fm3, r.fb, r.depth + 1 };
            }
        }
        return sum;
    }

    template <typename T, typename F>
    __host__ __device__ __forceinline__
    T adaptive_quadrature_2d_device(F func, real_t x0, real_t x1, real_t y0, real_t y1,
                             real_t tol, int min_depth = 2, int max_depth = 20)
        {
            auto g = [&](real_t x) -> T {
                auto fy = [&](real_t y) { return func(x, y); };
                return adaptive_quadrature_device<T>(fy, y0, y1, tol, min_depth, max_depth);
            };
            return adaptive_quadrature_device<T>(g, x0, x1, tol, min_depth, max_depth);
        }


}

#endif // VENTUSGEN_MATH_UTILS_CUH
