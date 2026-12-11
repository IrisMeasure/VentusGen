//
// Validation base utilities for TurbSim, providing predicate-based validate/warn helpers and common TOML parameter predicates.
#ifndef VENTUSGEN_VALIDATION_BASE_H
#define VENTUSGEN_VALIDATION_BASE_H

#include <vector>

#include "../result/result.h"
#include "../predicate/predicate.h"
#include "../core/aliases.h"
#include "../core/concepts.h"
#include "../io/input/input_parameters.h"


namespace ventusgen::validation {
    using VPred = AnyPredicate<TomlVariant>;
    using BVPred = AnyBinaryPredicate<TomlVariant>;

    inline constexpr auto VAR = pred::VarRef<TomlVariant> {};
    inline constexpr auto VAR0 = pred::VarRef<TomlVariant> {};
    inline constexpr auto VAR1 = pred::VarRef<TomlVariant> {};

    template <typename Pred, typename T>
    requires std::predicate<Pred, T>
    [[nodiscard]] Status validate(const T &val, const Pred& pred, std::string_view err_message) {
        if (!pred(val))
            return {Severity::fatal, std::string(err_message)};
        return {Severity::ok, {}};
    }

    template <typename Pred, typename T>
    requires std::predicate<Pred, T>
    [[nodiscard]] Status validate_if(bool condition, const T &val, const Pred& pred, std::string_view err_message) {
        if (condition && !pred(val))
            return {Severity::fatal, std::string(err_message)};
        return {Severity::ok, {}};
    }

    // Strange lazy evaluation
    template<typename Pred, typename Callable>
    requires std::invocable<Callable> && std::predicate<Pred, std::invoke_result_t<Callable>>
    [[nodiscard]] Status validate_if(bool condition, const Callable f, const Pred& pred, std::string_view err_message) {
        if (condition && !pred(f()))
            return {Severity::fatal, std::string(err_message)};
        return {Severity::ok, {}};
    }

    template <typename Pred, typename T0, typename T1>
    requires std::predicate<Pred, T0, T1>
    [[nodiscard]] Status validate(const T0 &val0, const T1 &val1, const Pred& pred, std::string_view err_message) {
        if (!pred(val0, val1))
            return {Severity::fatal, std::string(err_message)};
        return {Severity::ok, {}};
    }

    template <typename Pred, typename T0, typename T1>
    requires std::predicate<Pred, T0, T1>
    [[nodiscard]] Status validate_if(bool condition, const T0 &val0, const T1 &val1, const Pred& pred, std::string_view err_message) {
        if (condition && !pred(val0, val1))
            return {Severity::fatal, std::string(err_message)};
        return {Severity::ok, {}};
    }

    [[nodiscard]] Status validate(const TomlPair &param_pair,
                                            const VPred& pred,
                                            std::string_view err_message);

    [[nodiscard]] Status validate_if(bool condition, const TomlPair &param_pair,
                                            const VPred& pred,
                                            std::string_view err_message);

    [[nodiscard]] Status validate(const TomlPair &param_pair0,
                                        const TomlPair &param_pair1,
                                        const BVPred& pred,
                                        std::string_view err_message);

    [[nodiscard]] Status validate_if(bool condition, const TomlPair &param_pair0,
                                    const TomlPair &param_pair1,
                                    const BVPred& pred,
                                    std::string_view err_message);

    template <typename Pred, typename T>
    requires std::predicate<Pred, T>
    [[nodiscard]] Status warn(const T &val, const Pred& pred,
                                        std::string_view err_message,
                                        Severity sev = Severity::warning) {
        if (pred(val))
            return {sev, std::string(err_message)};
        return {Severity::ok, {}};
    }

    template <typename Pred, typename T>
    requires std::predicate<Pred, T>
    [[nodiscard]] Status warn_if(bool condition, const T &val,
                                        const Pred& pred, std::string_view err_message,
                                        Severity sev = Severity::warning) {
        if (condition && pred(val))
            return {sev, std::string(err_message)};
        return {Severity::ok, {}};
    }


    [[nodiscard]] Status warn(const TomlPair &param_pair,
                                        const VPred& pred,
                                        std::string_view warn_message,
                                        Severity sev = Severity::warning);

    [[nodiscard]] Status warn(const TomlPair &param_pair0,
                                const TomlPair &param_pair1,
                                const BVPred& pred,
                                std::string_view warn_message,
                                Severity sev = Severity::warning);

    [[nodiscard]] Status warn_if(bool condition, const TomlPair &param_pair,
                                        const VPred& pred,
                                        std::string_view warn_message,
                                        Severity sev = Severity::warning);

    Status warn_if(bool condition, const TomlPair &param_pair0, const TomlPair &param_pair1,
                                    const BVPred& pred,
                                    std::string_view warn_message, Severity sev = Severity::warning);

    [[nodiscard]] Status warn_if(bool condition, const TomlPair &param_pair,
                                           std::string_view warn_message, Severity sev = Severity::warning);

    // Basic predicate version
    bool when(const TomlPair &param_pair, const VPred& pred);


    template <ExtendedTomlVariantType T>
    bool when(const TomlPair &param_pair, const T& value)
    {
        if constexpr (StringLike<T>) {
            return when(param_pair, VAR.ieq(value)); // Ignore case
        }
        else {
            return when(param_pair, VAR == value);
        }
    }

    template <ExtendedTomlVariantType T>
    bool when(const TomlPair &param_pair, std::initializer_list<T> value)
    {
        if constexpr (StringLike<T>) {
            return when(param_pair, VAR.ione_of(value)); // Ignore case
        }
        else {
            return when(param_pair, VAR.one_of(value));
        }
    }

    template <typename Range>
    requires InputRange<Range> &&
             ExtendedTomlVariantType<std::ranges::range_value_t<Range>>
    bool when(const TomlPair &param_pair, Range value)
    {
        using ElementType = std::ranges::range_value_t<Range>;
        if constexpr (StringLike<ElementType>) {
            return when(param_pair, VAR.ione_of(std::move(value)));
        }
        else {
            return when(param_pair, VAR.one_of(std::move(value)));
        }
    }

    Predicate<std::string> is_existing_file();
    Predicate<std::string> is_dir();

    inline const auto is_int = VPred::type_check<int64>();
    inline const auto is_double = VPred::type_check<double>();
    inline const auto is_bool =  VPred::type_check<bool>();
    inline const auto is_string = VPred::type_check<std::string>();
    inline const auto is_array =  VPred::type_check<vec1d>();
    // For string comparisons, all use the ignore_case version
    inline const auto is_default = VAR.ieq("DEFAULT");
    inline const auto is_file = VPred(is_existing_file());
    inline const auto is_pos_array = VPred(pred::all_gt<vec1d>(0.0));
    inline const auto is_non_neg_array = VPred(pred::all_ge<vec1d>(0.0));
    // First element strictly positive, later elements unconstrained: the
    // InCDec* layout is {decrement a > 0, offset b arbitrary} (TurbSim parity).
    inline const auto is_pos_first_array = VPred(pred::first_gt<vec1d>(0.0));

    inline const auto is_real = is_int || is_double;
    // todo: allowing "ALL" is a deprecated mechanism. Theoretically, "DEFAULT" should be used.

    constexpr std::string_view bool_msg = "must be a boolean.";
    constexpr std::string_view int_msg = "must be an integer.";
    constexpr std::string_view number_msg = "must be a real number.";
    constexpr std::string_view pos_msg = "must be a positive number.";
    constexpr std::string_view non_neg_msg = "must be an non-negative number.";
    constexpr std::string_view file_msg = "must be a existing file.";
    constexpr std::string_view pos_or_default_msg = R"(must be a positive number; or "DEFAULT")";
    constexpr std::string_view non_neg_or_default_msg = R"(must be a non-negative number; or "DEFAULT")";
}

#endif // VENTUSGEN_VALIDATION_BASE_H
