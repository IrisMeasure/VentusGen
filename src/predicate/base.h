//
// Defines predicate aliases and variant index/promotion utilities for turbsim.
// Provides Predicate, BinaryPredicate, variant_index_v, and try_promote.

#ifndef VENTUSGEN_PREDICATE_BASE_H
#define VENTUSGEN_PREDICATE_BASE_H

#include <functional>
#include <optional>

#include "../core/concepts.h"

namespace ventusgen {
    template <typename T>
    using Predicate = std::function<bool(const T&)>;

    template <typename T0, typename T1>
    using BinaryPredicate = std::function<bool(const T0&, const T1&)>;

    // Get the index of a type T in std::variant<Ts...>
    template <typename T, typename... Ts>
    consteval std::size_t compute_variant_index()
    {
        constexpr bool matches[] = {std::is_same_v<T, Ts>...};
        for (std::size_t i = 0; i < sizeof...(Ts); ++i) { if (matches[i]) return i; }
        return sizeof...(Ts);
    }
    template <typename T, typename Variant>
    struct variant_index_impl;
    template <typename T, typename... Ts>
    struct variant_index_impl<T, std::variant<Ts...>>
    {
        static constexpr std::size_t value = compute_variant_index<T, Ts...>();
    };
    template <typename Variant, typename T>
    inline constexpr std::size_t variant_index_v = variant_index_impl<T, Variant>::value;

    template <Numeric NumericType, typename Variant>
    std::optional<NumericType> try_promote(const Variant& variant)
    {
        return std::visit([]<typename T>(const T& val) -> std::optional<NumericType> {
            if constexpr (Numeric<T>) { return static_cast<NumericType>(val); }
            else { return std::nullopt; }
        }, variant);
    }
}

#endif // VENTUSGEN_PREDICATE_BASE_H
