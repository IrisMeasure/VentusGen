//
// Defines AnyBinaryPredicate, a type-erased binary predicate over a variant type,
// and helper functions for combining unary and binary predicates.

#ifndef VENTUSGEN_PREDICATE_ANY_BINARY_PREDICATE_H
#define VENTUSGEN_PREDICATE_ANY_BINARY_PREDICATE_H

#include <functional>
#include <variant>

#include "base.h"
#include "any_predicate.h"

namespace ventusgen {

    template <typename Variant>
    class AnyBinaryPredicate
    {
        std::function<bool(const Variant&, const Variant&)> func;

    public:
        AnyBinaryPredicate() = default;

        template <typename T0, typename T1>
        AnyBinaryPredicate(BinaryPredicate<T0, T1> pred)
            : func([p = std::move(pred),
                    idx0 = variant_index_v<Variant, T0>,
                    idx1 = variant_index_v<Variant, T1>
                ](const Variant& v0, const Variant& v1) {
                    if (v0.index() != idx0 || v1.index() != idx1) { return false; }
                    return p(*std::get_if<T0>(&v0), *std::get_if<T1>(&v1));
                })
        {
            static_assert(variant_index_v<Variant, T0> < std::variant_size_v<Variant>,
                          "Type T0 must be one of the alternatives in the Variant!");
            static_assert(variant_index_v<Variant, T1> < std::variant_size_v<Variant>,
                          "Type T1 must be one of the alternatives in the Variant!");
        }

        AnyBinaryPredicate(std::function<bool(const Variant&, const Variant&)> pred) : func(pred) {}

        template <typename NumericType0, typename NumericType1>
        static AnyBinaryPredicate promote_from(BinaryPredicate<NumericType0, NumericType1> pred)
        {
            AnyBinaryPredicate result;
            result.func = [p = std::move(pred)](const Variant& v0, const Variant& v1) -> bool {
                auto val0 = try_promote<NumericType0>(v0);
                auto val1 = try_promote<NumericType1>(v1);
                if (val0 && val1) { return p(*val0, *val1); }
                return false;
            };
            return result;
        }

        static AnyBinaryPredicate always_true()
        {
            AnyBinaryPredicate result;
            result.func = [](const Variant&, const Variant&) { return true; };
            return result;
        }

        static AnyBinaryPredicate always_false()
        {
            AnyBinaryPredicate result;
            result.func = [](const Variant&, const Variant&) { return false; };
            return result;
        }

        template <typename T0, typename T1>
        static AnyBinaryPredicate type_check()
        {
            AnyBinaryPredicate result;
            result.func = [idx0 = variant_index_v<Variant, T0>,
                    idx1 = variant_index_v<Variant, T1>]
            (const Variant& v0, const Variant& v1) { return v0.index() == idx0 && v1.index() == idx1; };
            return result;
        }

        template <typename T0>
        static AnyBinaryPredicate type_check_0()
        {
            AnyBinaryPredicate result;
            result.func = [idx0 = variant_index_v<Variant, T0>](const Variant& v0, const Variant&) { return v0.index() == idx0; };
            return result;
        }

        template <typename T1>
        static AnyBinaryPredicate type_check_1()
        {
            AnyBinaryPredicate result;
            result.func = [idx1 = variant_index_v<Variant, T1>](const Variant&, const Variant& v1) { return v1.index() == idx1; };
            return result;
        }

        [[nodiscard]] bool check(const Variant& v0, const Variant& v1) const { return func ? func(v0, v1) : false; }

        friend AnyBinaryPredicate operator||(AnyBinaryPredicate lhs, AnyBinaryPredicate rhs)
        {
            AnyBinaryPredicate result;
            result.func = [l = std::move(lhs), r = std::move(rhs)](const Variant& variant0, const Variant& variant1) {
                return l.check(variant0, variant1) || r.check(variant0, variant1);
            };
            return result;
        }

        friend AnyBinaryPredicate operator&&(AnyBinaryPredicate lhs, AnyBinaryPredicate rhs)
        {
            AnyBinaryPredicate result;
            result.func = [l = std::move(lhs), r = std::move(rhs)](const Variant& variant0, const Variant& variant1) {
                return l.check(variant0, variant1) && r.check(variant0, variant1);
            };
            return result;
        }

        friend AnyBinaryPredicate operator!(AnyBinaryPredicate p)
        {
            AnyBinaryPredicate result;
            result.func = [captured = std::move(p)](const Variant& variant0, const Variant& variant1) { return !captured.check(variant0, variant1); };
            return result;
        }

        bool operator()(const Variant& variant0, const Variant& variant1) const { return check(variant0, variant1); }
    };

    template<typename Variant>
    AnyBinaryPredicate<Variant> attach_first(AnyBinaryPredicate<Variant> bpred, AnyPredicate<Variant> pred) {
        return AnyBinaryPredicate<Variant>([p1 = std::move(pred), p2 = std::move(bpred)](const Variant& variant0, const Variant& variant1) {
            return p1(variant0) && p2(variant0, variant1); // p1 is applied to v0
        });
    }
    template<typename Variant>
    AnyBinaryPredicate<Variant> attach_second(AnyBinaryPredicate<Variant> bpred, AnyPredicate<Variant> pred) {
        return AnyBinaryPredicate<Variant>([p1 = std::move(pred), p2 = std::move(bpred)](const Variant& variant0, const Variant& variant1) {
            return p1(variant1) && p2(variant0, variant1); // p1 is applied to v1
        });
    }

    template<typename Variant>
    AnyBinaryPredicate<Variant> cartesian_prod(AnyPredicate<Variant> lhs, AnyPredicate<Variant> rhs)
    {
        return AnyBinaryPredicate<Variant>([lhs, rhs](const Variant& variant0, const Variant& variant1) { return lhs(variant0) && rhs(variant1); });
    }

    template<typename Variant>
    AnyBinaryPredicate<Variant> cartesian_sum(AnyPredicate<Variant> lhs, AnyPredicate<Variant> rhs)
    {
        return AnyBinaryPredicate<Variant>([lhs, rhs](const Variant& variant0, const Variant& variant1) { return lhs(variant0) || rhs(variant1); });
    }
}

#endif // VENTUSGEN_PREDICATE_ANY_BINARY_PREDICATE_H
