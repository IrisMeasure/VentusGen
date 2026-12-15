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
        constexpr std::string_view extended_method_msg =
            R"(must be "none" or "SparseLLT".)";
        collector += validate(ventus_options.extended_method, VAR.ione_of({"none", "SparseLLT"}), extended_method_msg);
        collector += validate(ventus_options.sparse_tol, is_real && VAR >= 0 && VAR < 1,
                              "must be a real number in [0, 1).");
        collector += validate(ventus_options.sparse_density, is_real && VAR > 0 && VAR <= 1,
                              "must be a real number in (0, 1].");
        // Decks written for a newer schema may use keys this build does not know
        // yet, so anything above the version implemented here is rejected outright.
        constexpr std::string_view schema_msg =
            R"(must be an integer in [1, the input-schema version of this build]; a larger value needs a newer VentusGen.)";
        collector += validate(ventus_options.schema_version,
                              is_int && VAR >= 1 && VAR <= input_schema_version, schema_msg);
#ifdef ENABLE_CUDA
        // The CUDA backend always factorizes with cuSolverDn's in-place potrf and
        // does not implement the sparse policy. Dropping the request is safe -- the
        // dense path is the reference -- so this is a warning rather than an error,
        // but it must not be silent.
        constexpr std::string_view cuda_llt_msg =
            R"(is ignored on CUDA builds: the coherence matrix is factorized with cuSolverDn's dense potrf, so SparseTol and SparseDensity have no effect.)";
        collector += warn(ventus_options.extended_method, VAR.ione_of({"SparseLLT"}), cuda_llt_msg);
#endif
    }
}
