//
// Validates VentusGen options and, when USE_EXPR is enabled, user expressions.

#include <fmt/format.h>

#include "base.h"
#include "../io/input/input_parameters.h"

#ifdef USE_EXPR
#include <exprtk.hpp>
#endif

namespace ventusgen::ventus::validation {
    using namespace ventusgen::validation;
#ifdef USE_EXPR
    void validate_expr(const bool is_uniform, const std::string& expr_str, StatusAggregator& collector)
    {
        exprtk::symbol_table<real_t> symbol_table;
        real_t f, z, u, k, spec;

        symbol_table.add_variable("f", f);
        symbol_table.add_variable("k", k);
        symbol_table.add_variable("spec", spec);

        if (!is_uniform) {
            symbol_table.add_variable("z", z);
            symbol_table.add_variable("u", u);
        }

        exprtk::expression<real_t> expr;
        expr.register_symbol_table(symbol_table);

        exprtk::parser<real_t> parser;
        const auto success = parser.compile(expr_str, expr);

        auto expr_rule = [&](const std::string &es) { return success; };
        collector += validate(expr_str, expr_rule, fmt::format("Expression error. {}", parser.error()));
    }
#endif
    void validate_ventus_options(const VentusOptions& ventus_options, StatusAggregator& collector)
    {
        collector += validate(ventus_options.parallelism, is_int && VAR >= 0, "must be an non-negative integer");
        constexpr std::string_view noise_mode_msg =
            R"(must be "TurbSim" or "ExactGaussian".)";
        collector += validate(ventus_options.noise_mode, VAR.ione_of({"TurbSim", "ExactGaussian"}), noise_mode_msg);
    }
}
