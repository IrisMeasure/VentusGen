// Defines a collection of reusable C++20 concepts for type constraints.
// Covers numeric types, ranges/containers, TOML data variants, and spectrum functors.

#ifndef VENTUSGEN_CORE_CONCEPTS_H
#define VENTUSGEN_CORE_CONCEPTS_H

#include <concepts>
#include <functional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

#include "aliases.h"

namespace ventusgen {
    template <typename T>
    concept StringLike = std::convertible_to<T, std::string_view>;

    template <typename T>
    concept TomlVariantType = std::same_as<T, std::monostate>
                        || std::same_as<T, int64>
                        || std::same_as<T, double>
                        || std::same_as<T, std::string>
                        || std::same_as<T, bool>
                        || std::same_as<T, vec1d>;

    template <typename T>
    concept ExtendedTomlVariantType = TomlVariantType<T> || std::integral<T> || StringLike<T>;

    template<typename T>
    concept Arithmetic = std::is_arithmetic_v<T>;

    template <typename T>
    concept Numeric = std::is_arithmetic_v<T> &&
                  !std::is_same_v<std::remove_cvref_t<T>, bool> &&
                  !std::is_same_v<std::remove_cvref_t<T>, char> &&
                  !std::is_same_v<std::remove_cvref_t<T>, signed char> &&
                  !std::is_same_v<std::remove_cvref_t<T>, unsigned char> &&
                  !std::is_same_v<std::remove_cvref_t<T>, wchar_t> &&
                  !std::is_same_v<std::remove_cvref_t<T>, char8_t> &&
                  !std::is_same_v<std::remove_cvref_t<T>, char16_t> &&
                  !std::is_same_v<std::remove_cvref_t<T>, char32_t>;

    template<typename T>
    concept FloatingPoint = std::is_floating_point_v<T>;

    template<typename T>
    concept BinarySearchable =
        std::ranges::random_access_range<T> &&
        std::strict_weak_order<std::less<>, std::ranges::range_value_t<T>, std::ranges::range_value_t<T>>;

    template<typename T>
    concept FloatingBinarySearchable = BinarySearchable<T> && FloatingPoint<std::ranges::range_value_t<T>>;

    template<typename T>
    concept FloatingRandomAccessRange = std::ranges::random_access_range<T> && FloatingPoint<std::ranges::range_value_t<T>>;

    template<typename T>
    concept InputRange = std::ranges::input_range<T>;

    template<typename T>
    concept ArrayLike = std::ranges::contiguous_range<T> && std::ranges::sized_range<T> && Numeric<std::ranges::range_value_t<T>>;

    template<typename F>
    concept UniformSpectrumFunctor = requires (const F& fn, real_t f, int k, VectorXr &out){
        { fn(f, k) } -> std::convertible_to<real_t>;
        { fn(f, k, out) } -> std::same_as<void>;
    };

    template<typename F>
    concept HeightDependentSpectrumFunctor = requires (const F &fn, real_t f, real_t z, real_t u,
                                          const VectorXr& zs, const VectorXr& us, const int k, VectorXr &out) {
        { fn(f, z, u, k) } -> std::convertible_to<real_t>;
        { fn(f, zs, us, k, out) } -> std::same_as<void>;
    };

    template<typename F>
    concept SpectrumFunctor = UniformSpectrumFunctor<F> || HeightDependentSpectrumFunctor<F>;

    template<typename F>
    concept SpectralTensorFunctor = requires (const F &fn, real_t kx, real_t ky, real_t kz, const Vector3cr& rnd) {
        { fn(kx, ky, kz) } -> std::same_as<Matrix3r>;
        { fn.matrix_l(kx, ky, kz) } -> std::same_as<Matrix3r>;
        { fn.apply_filter(kx, ky, kz, rnd) } -> std::same_as<Vector3cr>;
    };

}

#endif // VENTUSGEN_CORE_CONCEPTS_H
