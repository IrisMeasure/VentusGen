//
// Predicate implementation header for turbsim.
// Defines Predicate factory functions for comparisons, approximate equality,
// normalized string matching, container membership, and uniqueness checks,
// along with helper traits such as safe_storage_type and container_key_traits.

#ifndef VENTUSGEN_PREDICATE_IMPL_H
#define VENTUSGEN_PREDICATE_IMPL_H

#include <unordered_set>
#include <utility>

#include "base.h"
#include "../core/utils.h"

namespace ventusgen::pred {
    template <typename T>
    Predicate<T> gt(T min_val) { return [min_val = std::move(min_val)](const T& actual) { return actual > min_val; }; }

    template <typename T>
    Predicate<T> ge(T min_val) { return [min_val = std::move(min_val)](const T& actual) { return actual >= min_val; }; }

    template <typename T>
    Predicate<T> lt(T max_val) { return [max_val = std::move(max_val)](const T& actual) { return actual < max_val; }; }

    template <typename T>
    Predicate<T> le(T max_val) { return [max_val = std::move(max_val)](const T& actual) { return actual <= max_val; }; }

    template <typename T>
    Predicate<T> eq(T expected) { return [expected = std::move(expected)](const T& actual) { return actual == expected; }; }

    template <typename T>
    Predicate<T> neq(T expected) { return [expected = std::move(expected)](const T& actual) { return actual != expected; }; }

    template <typename T>
        requires std::floating_point<T>
    Predicate<T> approx(const T& expected, const double eps = 1.49e-8) {
        return [=](const T& actual) {return std::abs(static_cast<double>(actual) - expected) < eps; };
    }

    inline Predicate<std::string> ieq(std::string_view expected)
    {
        std::string norm_expected = utils::normalize(expected);
        return [norm_expected = std::move(norm_expected)](const std::string& actual) { return utils::normalize(actual) == norm_expected; };
    }

    inline Predicate<std::string> nieq(std::string_view expected)
    {
        std::string norm_expected = utils::normalize(expected);
        return [norm_expected = std::move(norm_expected)](const std::string& actual) { return utils::normalize(actual) != norm_expected; };
    }

    template <typename T>
    Predicate<T> between(T min_val, T max_val)
    {
        return [min_val = std::move(min_val), max_val = std::move(max_val)](const T& actual) {
            return actual >= min_val && actual <= max_val;
        };
    }

    template <typename Container, typename ValT>
    Predicate<Container> all_gt(ValT min_val)
    {
        return [min_val = std::move(min_val)](const Container& actual) {
            return std::all_of(actual.begin(), actual.end(),
                               [min_val](const auto& x) { return x > min_val; });
        };
    }

    template <typename Container, typename ValT>
    Predicate<Container> all_ge(ValT min_val)
    {
        return [min_val = std::move(min_val)](const Container& actual) {
            return std::all_of(actual.begin(), actual.end(),
                               [min_val](const auto& x) { return x >= min_val; });
        };
    }

    template <typename Container, typename ValT>
    Predicate<Container> any_gt(ValT min_val)
    {
        return [min_val = std::move(min_val)](const Container& actual) {
            return std::any_of(actual.begin(), actual.end(), [min_val](const auto& x) { return x > min_val; });
        };
    }

    // Only the first element is constrained; the remaining elements are free.
    // Used for InCDec1/2/3, where the first value (the decrement, a) must be
    // positive while the second (the offset, b) may be any real number.
    template <typename Container, typename ValT>
    Predicate<Container> first_gt(ValT min_val)
    {
        return [min_val = std::move(min_val)](const Container& actual) {
            return !actual.empty() && actual.front() > min_val;
        };
    }

    template <typename Container>
    Predicate<Container> size_eq(size_t expected_size)
    {
        return [expected_size](const Container& actual) { return actual.size() == expected_size; };
    }


    template <typename C, typename = void>
    struct container_key_traits
    {
        using type = C::value_type;
    };

    template <typename C>
    struct container_key_traits<C, std::void_t<typename C::key_type>>
    {
        using type = C::key_type;
    };

    template <typename C>
    using container_key_t = container_key_traits<C>::type;
    template <typename From, typename To>
    concept SafelyConvertibleTo = requires(From f)
    {
        To{f}; // If this line compiles, there is no narrowing conversion
    };

    template <typename T>
    struct safe_storage_type
    {
        using type = T;
    };

    // Specialization: const char* is automatically promoted to std::string
    template <>
    struct safe_storage_type<const char*>
    {
        using type = std::string;
    };

    template <>
    struct safe_storage_type<std::string_view>
    {
        using type = std::string;
    };

    // Specialization: int is automatically promoted to int64_t
    template <>
    struct safe_storage_type<int>
    {
        using type = int64;
    };

    template <typename T>
    using safe_storage_t = safe_storage_type<T>::type;

    template <typename ContainerType,
              typename TargetType = safe_storage_type<std::ranges::range_value_t<ContainerType>>::type>
        requires InputRange<ContainerType> &&
        SafelyConvertibleTo<std::ranges::range_value_t<ContainerType>, TargetType>
    Predicate<TargetType> one_of(ContainerType container)
    {
        return [container = std::move(container)](const TargetType& key) {
            // C++23: use ranges::contains directly
            if constexpr (requires { container.contains(key); }) { return container.contains(key); }
            else { return std::ranges::find(container, key) != std::ranges::end(container); }
        };
    }

    // ==========================================
    // 2. Initializer list version - merges the int/const char* specialization logic
    // ==========================================
    template <typename InitType, typename TargetType = safe_storage_t<InitType>>
        requires SafelyConvertibleTo<InitType, TargetType>
    Predicate<TargetType> one_of(std::initializer_list<InitType> init_list)
    {
        std::vector<TargetType> owning_container;
        owning_container.reserve(init_list.size());
        for (const auto& item : init_list) {
            owning_container.emplace_back(item); // Safe conversion happens automatically
        }
        return [owning_container = std::move(owning_container)](const TargetType& key) {
            return std::ranges::find(owning_container, key) != std::ranges::end(owning_container);
        };
    }

    // ==========================================
    // 3. Generic container version
    // ==========================================
    template <typename ContainerType,
              typename TargetType = safe_storage_type<std::ranges::range_value_t<ContainerType>>::type>
        requires InputRange<ContainerType> &&
        SafelyConvertibleTo<std::ranges::range_value_t<ContainerType>, TargetType>
    Predicate<TargetType> ione_of(ContainerType container)
    {
        return [container = std::move(container)](const TargetType& key) {
            TargetType norm_key = utils::normalize(key);
            return std::ranges::find_if(container, [&norm_key](const auto& item) {
                if constexpr (requires { item.first; }) { return utils::normalize(item.first) == norm_key; }
                else { return utils::normalize(item) == norm_key; }
            }) != std::ranges::end(container);
        };
    }

    // ==========================================
    // 4. Initializer list version - also merges the specialization logic
    // ==========================================
    template <typename InitType = const char*, typename TargetType = safe_storage_t<InitType>>
        requires SafelyConvertibleTo<InitType, TargetType>
    Predicate<TargetType> ione_of(std::initializer_list<InitType> init_list)
    {
        std::vector<TargetType> owning_container;
        owning_container.reserve(init_list.size());
        // Pre-normalize during construction
        for (const auto& item : init_list) { owning_container.emplace_back(utils::normalize(item)); }
        return [owning_container = std::move(owning_container)](const TargetType& key) {
            // At runtime, only normalize the input, then perform a strict lookup
            return std::ranges::find(owning_container,  utils::normalize(key)) != std::ranges::end(owning_container);
        };
    }

    // ==========================================
    // 1. Generic container version (Not One Of)
    // ==========================================
    template <typename ContainerType,
              typename TargetType = safe_storage_type<std::ranges::range_value_t<ContainerType>>::type>
        requires InputRange<ContainerType> &&
        SafelyConvertibleTo<std::ranges::range_value_t<ContainerType>, TargetType>
    Predicate<TargetType> not_one_of(ContainerType container)
    {
        return [container = std::move(container)](const TargetType& key) {
            if constexpr (requires { container.contains(key); }) { return !container.contains(key); } // Negate
            // C++23: ranges::find == end is equivalent to !ranges::contains
            else { return std::ranges::find(container, key) == std::ranges::end(container); }
        };
    }

    // ==========================================
    // 2. Initializer list version
    // ==========================================
    template <typename InitType, typename TargetType = safe_storage_t<InitType>>
        requires SafelyConvertibleTo<InitType, TargetType>
    Predicate<TargetType> not_one_of(std::initializer_list<InitType> init_list)
    {
        std::vector<TargetType> owning_container;
        owning_container.reserve(init_list.size());
        for (const auto& item : init_list) { owning_container.emplace_back(item); }
        return [owning_container = std::move(owning_container)](const TargetType& key) {
            return std::ranges::find(owning_container, key) == std::ranges::end(owning_container); // Negate
        };
    }

    // ==========================================
    // 3. Generic container version
    // ==========================================
    template <typename ContainerType,
              typename TargetType = safe_storage_type<std::ranges::range_value_t<ContainerType>>::type>
        requires InputRange<ContainerType> &&
        SafelyConvertibleTo<std::ranges::range_value_t<ContainerType>, TargetType>
    Predicate<TargetType> not_ione_of(ContainerType container)
    {
        return [container = std::move(container)](const TargetType& key) {
            TargetType norm_key = utils::normalize(key);
            // When find_if does not find a match, the iterator equals end, negated to true
            return std::ranges::find_if(container, [&norm_key](const auto& item) {
                if constexpr (requires { item.first; }) { return utils::normalize(item.first) == norm_key; }
                else { return utils::normalize(item) == norm_key; }
            }) == std::ranges::end(container); // Negate
        };
    }

    // ==========================================
    // 4. Initializer list version
    // ==========================================
    template <typename InitType = const char*, typename TargetType = safe_storage_t<InitType>>
        requires SafelyConvertibleTo<InitType, TargetType>
    Predicate<TargetType> not_ione_of(std::initializer_list<InitType> init_list)
    {
        std::vector<TargetType> owning_container;
        owning_container.reserve(init_list.size());
        for (const auto& item : init_list) { owning_container.emplace_back(utils::normalize(item)); }
        return [owning_container = std::move(owning_container)](const TargetType& key) {
            return std::ranges::find(owning_container, utils::normalize(key)) == std::ranges::end(owning_container);
        };
    }

    template <typename T>
    Predicate<T> pass() { return [](const T&) { return true; }; }

    template <typename T>
    Predicate<T> fail() { return [](const T&) { return false; }; }

    template<typename T>
    concept Hashable = std::regular<T> && requires(T a) { { std::hash<T>{}(a) } -> std::same_as<std::size_t>; };
    template<typename T>
    concept HashableRange = std::ranges::input_range<T> &&
                            Hashable<std::ranges::range_value_t<T>>;
    template<HashableRange ContainerType>
    auto no_dupe()
    {
        return [](const ContainerType& container) {
            std::unordered_set<std::ranges::range_value_t<ContainerType>> seen;
            for (const auto& x : container) {
                if (!seen.insert(x).second) return false;
            }
            return true;
        };
    }
}

#endif // VENTUSGEN_PREDICATE_IMPL_H
