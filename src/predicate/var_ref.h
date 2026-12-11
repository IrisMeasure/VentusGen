// Defines VarRef, a variable reference predicate with arithmetic and comparison helpers.
//

#ifndef VENTUSGEN_PREDICATE_VAR_REF_H
#define VENTUSGEN_PREDICATE_VAR_REF_H

#include "any_predicate.h"
#include "any_binary_predicate.h"
#include "impl.h"

namespace ventusgen::pred {
    template <typename Variant>
    class VarRef
    {
        // ======================================================================
        // 1. Numeric comparison (operator overloads)
        // Core logic: force promote_from and promote integers to double to avoid truncation
        // ======================================================================
        double _add = 0.0;
        double _mul = 1.0;
        VarRef(const double add_v, const double mul_v) : _add(add_v), _mul(mul_v) {}

    public:
        VarRef() = default;
        friend VarRef operator+(const VarRef& vr, double val) { return VarRef(vr._add + val, vr._mul); }
        friend VarRef operator+(double val, const VarRef& vr) { return VarRef(vr._add + val, vr._mul); }
        friend VarRef operator-(const VarRef& vr, double val) { return VarRef(vr._add - val, vr._mul); }
        friend VarRef operator-(double val, const VarRef& vr) { return VarRef(val - vr._add, -vr._mul); }
        friend VarRef operator*(const VarRef& vr, double val) { return VarRef(vr._add * val, vr._mul * val); }
        friend VarRef operator*(double val, const VarRef& vr) { return VarRef(vr._add * val, vr._mul * val); }
        friend VarRef operator-(const VarRef& vr) { return VarRef(-vr._add, -vr._mul); }
        friend VarRef operator/(const VarRef& vr, double val) { return VarRef(vr._add / val, vr._mul / val); }
        friend VarRef operator/(double val, const VarRef& vr) = delete;

        template <Arithmetic T>
        AnyPredicate<Variant> operator>(T val) const
        {
            auto target = static_cast<double>(val);
            double add = _add, mul = _mul;
            return AnyPredicate<Variant>::template promote_from<double>([add, mul, target](const double& actual) {
                return actual * mul + add > target;
            });
        }

        friend AnyBinaryPredicate<Variant> operator>(const VarRef& lhs, const VarRef& rhs)
        {
            double add0 = lhs._add, mul0 = lhs._mul;
            double add1 = rhs._add, mul1 = rhs._mul;

            return AnyBinaryPredicate<Variant>::template promote_from<double, double>(
                [add0, mul0, add1, mul1](const double& v0, const double& v1) { return v0 * mul0 + add0 > v1 * mul1 + add1; }
            );
        }

        template <Arithmetic T>
        AnyPredicate<Variant> operator>=(T val) const
        {
            auto target = static_cast<double>(val);
            double add = _add, mul = _mul;
            return AnyPredicate<Variant>::template promote_from<double>([add, mul, target](const double& actual) {
                return actual * mul + add >= target;
            });
        }

        friend AnyBinaryPredicate<Variant> operator>=(const VarRef& lhs, const VarRef& rhs)
        {
            double add0 = lhs._add, mul0 = lhs._mul;
            double add1 = rhs._add, mul1 = rhs._mul;
            return AnyBinaryPredicate<Variant>::template promote_from<double, double>(
                [add0, mul0, add1, mul1](const double& v0, const double& v1) { return v0 * mul0 + add0 >= v1 * mul1 + add1; }
            );
        }

        template <Arithmetic T>
        AnyPredicate<Variant> operator<(T val) const
        {
            auto target = static_cast<double>(val);
            double add = _add, mul = _mul;
            return AnyPredicate<Variant>::template promote_from<double>([add, mul, target](const double& actual) {
                return actual * mul + add < target;
            });
        }

        friend AnyBinaryPredicate<Variant> operator<(const VarRef& lhs, const VarRef& rhs)
        {
            double add0 = lhs._add, mul0 = lhs._mul;
            double add1 = rhs._add, mul1 = rhs._mul;
            return AnyBinaryPredicate<Variant>::template promote_from<double, double>(
                [add0, mul0, add1, mul1](const double& v0, const double& v1) { return v0 * mul0 + add0 < v1 * mul1 + add1; }
            );
        }

        template <Arithmetic T>
        AnyPredicate<Variant> operator<=(T val) const
        {
            auto target = static_cast<double>(val);
            double add = _add, mul = _mul;
            return AnyPredicate<Variant>::template promote_from<double>([add, mul, target](const double& actual) {
                return actual * mul + add <= target;
            });
        }

        friend AnyBinaryPredicate<Variant> operator<=(const VarRef& lhs, const VarRef& rhs)
        {
            double add0 = lhs._add, mul0 = lhs._mul;
            double add1 = rhs._add, mul1 = rhs._mul;

            return AnyBinaryPredicate<Variant>::template promote_from<double, double>(
                [add0, mul0, add1, mul1](const double& v0, const double& v1) { return v0 * mul0 + add0 <= v1 * mul1 + add1; }
            );
        }

        // ======================================================================
        // 2. Equality/inequality (operator overloads)
        // Core logic: strict type matching, with special handling for C-style strings
        // ======================================================================

        // Intercept const char* and convert it to std::string for strict matching
        // todo: concepts could be used here to impose broader constraints
        AnyPredicate<Variant> operator==(const char* val) const { return pred::eq(std::string(val)); }

        AnyPredicate<Variant> operator!=(const char* val) const { return pred::neq(std::string(val)); }

        // Lenient matching for general arithmetic types
        template <Arithmetic T>
        AnyPredicate<Variant> operator==(T val) const
        {
            if constexpr (std::is_same_v<T, bool>) { return AnyPredicate<Variant>(pred::eq(val)); }
            else { return AnyPredicate<Variant>::promote_from(pred::eq(static_cast<double>(val))); }
        }

        template <Arithmetic T>
        AnyPredicate<Variant> operator!=(T val) const
        {
            if constexpr (std::is_same_v<T, bool>) { return AnyPredicate<Variant>(pred::neq(val)); }
            else { return AnyPredicate<Variant>::promote_from(pred::neq(static_cast<double>(val))); }
        }

        template <typename T>
            requires (!std::is_arithmetic_v<T> && !std::is_same_v<T, const char*>)
        AnyPredicate<Variant> operator==(T val) const { return pred::eq(std::move(val)); }

        template <typename T>
            requires (!std::is_arithmetic_v<T> && !std::is_same_v<T, const char*>)
        AnyPredicate<Variant> operator!=(T val) const { return pred::neq(std::move(val)); }

        // Floating-point tolerance
        template <typename T>
            requires std::floating_point<T>
        AnyPredicate<Variant> approx(T val) const { return AnyPredicate<Variant>::promote_from(pred::approx(static_cast<double>(val))); }

        AnyPredicate<Variant> type_eq(const char* val) const { return pred::eq(std::string(val)); }

        AnyPredicate<Variant> type_neq(const char* val) const { return pred::neq(std::string(val)); }

        // General types: strict matching (type + value must match exactly)
        template <typename T>
            requires (!std::same_as<T, const char*>)
        AnyPredicate<Variant> type_eq(T val) const { return pred::eq(std::move(val)); }

        template <typename T>
            requires (!std::same_as<T, const char*>)
        AnyPredicate<Variant> type_neq(T val) const { return pred::neq(std::move(val)); }

        // Numeric closed interval (uses promote_from)
        template <Arithmetic T>
        AnyPredicate<Variant> between(T min_val, T max_val) const
        {
            return AnyPredicate<Variant>::promote_from(
                pred::between(static_cast<double>(min_val), static_cast<double>(max_val)));
        }

        // Set containment (strict type matching)
        template <typename T>
        AnyPredicate<Variant> one_of(std::initializer_list<T> init_list) const { return pred::one_of(init_list); }

        template <typename ContainerType>
        AnyPredicate<Variant> one_of(ContainerType container) const { return pred::one_of(std::move(container)); }

        // Set non-containment (strict type matching)
        template <typename T>
        AnyPredicate<Variant> not_one_of(std::initializer_list<T> init_list) const { return pred::not_one_of(init_list); }

        template <typename ContainerType>
        AnyPredicate<Variant> not_one_of(ContainerType container) const { return pred::not_one_of(std::move(container)); }

        // ======================================================================
        // 4. String-specific methods (case-insensitive)
        // Core logic: do not abuse ==; express semantics explicitly through method names
        // ======================================================================

        [[nodiscard]] AnyPredicate<Variant> ieq(std::string_view expected) const { return pred::ieq(expected); }

        [[nodiscard]] AnyPredicate<Variant> nieq(std::string_view expected) const { return pred::nieq(expected); }

        [[nodiscard]] AnyPredicate<Variant> ione_of(std::initializer_list<const char*> init_list) const { return pred::ione_of(init_list); }

        [[nodiscard]] AnyPredicate<Variant> not_ione_of(std::initializer_list<const char*> init_list) const { return pred::not_ione_of(init_list); }

        template <InputRange Range>
        AnyPredicate<Variant> ione_of(Range&& range) const { return pred::ione_of(std::forward<Range>(range)); }

        template <InputRange Range>
        AnyPredicate<Variant> not_ione_of(Range&& range) const { return pred::not_ione_of(std::forward<Range>(range)); }
    };
}


#endif // VENTUSGEN_PREDICATE_VAR_REF_H
