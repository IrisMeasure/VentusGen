//
// Defines AnyPredicate, a type-erased predicate for std::variant with logical operators.

#ifndef VENTUSGEN_PREDICATE_ANY_PREDICATE_H
#define VENTUSGEN_PREDICATE_ANY_PREDICATE_H

#include <functional>
#include <variant>

#include "base.h"

namespace ventusgen {
    template <typename Variant>
    class AnyPredicate
    {
        std::function<bool(const Variant&)> func;

    public:
        AnyPredicate() = default;

        template <typename T>
        AnyPredicate(Predicate<T> pred)
            : func([p = std::move(pred), target_idx = variant_index_v<Variant, T>](const Variant& variant) {
                if (variant.index() != target_idx) return false;
                return p(*std::get_if<T>(&variant));
            })
        {
            static_assert(variant_index_v<Variant, T> < std::variant_size_v<Variant>,
                          "Type T must be one of the alternatives in the Variant!");
        }

        template <typename NumericType>
        static AnyPredicate promote_from(Predicate<NumericType> pred)
        {
            AnyPredicate result;
            result.func = [p = std::move(pred)](const Variant& variant) -> bool {
                auto val = try_promote<NumericType>(variant);
                if (val) { return p(*val); }
                return false;
            };
            return result;
        }

        [[nodiscard]] bool check(const Variant& variant) const { return func ? func(variant) : false; }

        template <typename T>
        static AnyPredicate type_check()
        {
            AnyPredicate result;
            result.func = [target_idx = variant_index_v<Variant, T>](const Variant& variant) { return variant.index() == target_idx; };
            return result;
        }

        static AnyPredicate always_true()
        {
            AnyPredicate result;
            result.func = [](const Variant&) { return true; };
            return result;
        }

        static AnyPredicate always_false()
        {
            AnyPredicate result;
            result.func = [](const Variant&) { return false; };
            return result;
        }

        friend AnyPredicate operator||(AnyPredicate lhs, AnyPredicate rhs)
        {
            AnyPredicate result;
            result.func = [l = std::move(lhs), r = std::move(rhs)](const Variant& variant) { return l(variant) || r(variant); };
            return result;
        }

        friend AnyPredicate operator&&(AnyPredicate lhs, AnyPredicate rhs)
        {
            AnyPredicate result;
            result.func = [l = std::move(lhs), r = std::move(rhs)](const Variant& variant) { return l(variant) && r(variant); };
            return result;
        }

        // Boolean complement
        // For an existing std::variant<int, double>, if this predicate pred already holds int > 0
        // This implies that if the input variant holds an int, it checks whether it is > 0, while holding a double directly returns false
        // Therefore, the complemented result is: for a variant holding an int, it checks whether it is <= 0, while holding a double directly returns true
        // It is complete in the sense of Boolean algebra, but may not match your intuition
        friend AnyPredicate operator!(AnyPredicate p)
        {
            AnyPredicate result;
            result.func = [captured = std::move(p)](const Variant& variant) { return !captured(variant); };
            return result;
        }

        // Symmetric difference
        friend AnyPredicate operator^(AnyPredicate lhs, AnyPredicate rhs)
        {
            AnyPredicate result;
            result.func = [l = std::move(lhs), r = std::move(rhs)](const Variant& variant) {
                return (l(variant) && !r(variant)) || (!l(variant) && r(variant));
            };
            return result;
        }

        bool operator()(const Variant& variant) const { return check(variant); }
    };
}

#endif // VENTUSGEN_PREDICATE_ANY_PREDICATE_H
