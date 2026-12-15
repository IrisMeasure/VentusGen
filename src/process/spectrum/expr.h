// The Uniform EXPR model (UEXPR) and Height Dependent EXPR model (HDEXPR)
// Allow users to use custom turbulence spectra based on exprtk.
// Examples are in the separate plain text files

#ifndef VENTUSGEN_PROCESS_SPECTRUM_EXPR_H
#define VENTUSGEN_PROCESS_SPECTRUM_EXPR_H

#include <mutex>
#include <exprtk.hpp>

#include "../../core/aliases.h"

namespace ventusgen::cpsd {
    struct UexprSpectrum {
        std::string expression_str {};
        mutable real_t f_val {}, k_val {}, spectrum_val {};
        exprtk::symbol_table<real_t> table;
        exprtk::expression<real_t> expr;
        exprtk::parser<real_t> parser;

        mutable std::mutex mtx;

        UexprSpectrum(const UexprSpectrum&) = delete;
        UexprSpectrum& operator=(const UexprSpectrum&) = delete;
        UexprSpectrum(UexprSpectrum&&) = delete;
        UexprSpectrum& operator=(UexprSpectrum&&) = delete;
        ~UexprSpectrum() = default;

        // todo: Allow users to use other variables defined in the input file. Validation needed.
        UexprSpectrum(const std::string& expr_str) : expression_str(std::move(expr_str))
        {
            table.add_variable("f", f_val);
            table.add_variable("k", k_val);
            table.add_variable("spec", spectrum_val);
            expr.register_symbol_table(table);
            parser.compile(expression_str, expr);
        }

        real_t operator()(const real_t f, const int k) const {
            // Because the call modifies internal state, it is not thread-safe.
            std::lock_guard lock(mtx);
            f_val = f;
            k_val = static_cast<real_t>(k);
            return expr.value();
        }

        void operator()(const real_t f, const int k, VectorXr &out) const {
            out.setConstant((*this)(f, k));
        }

        void operator()(const VectorXr& fs, const int k, Eigen::Ref<MatrixXr> out) const {
            for (Eigen::Index i = 0; i < fs.size(); ++i) {
                out.col(i).setConstant((*this)(fs[i], k));
            }
        }
    };

    struct HdexprSpectrum {
        std::string expression_str {};
        mutable real_t f_val {}, z_val {}, u_val {}, k_val {}, spectrum_val {};
        exprtk::symbol_table<real_t> table;
        exprtk::expression<real_t> expr;
        exprtk::parser<real_t> parser;

        mutable std::mutex mtx;

        HdexprSpectrum(const HdexprSpectrum&) = delete;
        HdexprSpectrum& operator=(const HdexprSpectrum&) = delete;
        HdexprSpectrum(HdexprSpectrum&&) = delete;
        HdexprSpectrum& operator=(HdexprSpectrum&&) = delete;
        ~HdexprSpectrum() = default;

        HdexprSpectrum(const std::string& expr_str) : expression_str(std::move(expr_str))
        {
            table.add_variable("f", f_val);
            table.add_variable("z", z_val);
            table.add_variable("u", u_val);
            table.add_variable("k", k_val);
            table.add_variable("spec", spectrum_val);
            expr.register_symbol_table(table);
            parser.compile(expression_str, expr);
        }

        real_t operator()(const real_t f, const real_t z, const real_t u, const int k) const {
            std::lock_guard lock(mtx);
            f_val = f;
            z_val = z;
            u_val = u;
            k_val = static_cast<real_t>(k);
            return expr.value();
        }

        void operator()(const real_t f, const VectorXr &zs, const VectorXr &us, const int k, VectorXr &out) const
        {
            std::lock_guard lock(mtx);
            f_val = f;
            k_val = static_cast<real_t>(k);
            for (auto i = 0; i < zs.size(); ++i) {
                z_val = zs(i);
                u_val = us(i);
                out(i) = expr.value();
            }
        }

        void operator()(const VectorXr& fs, const VectorXr &zs, const VectorXr &us, const int k, Eigen::Ref<MatrixXr> out) const
        {
            std::lock_guard lock(mtx);
            VectorXr out_temp(out.rows());
            k_val = static_cast<real_t>(k);
            for (auto j = 0; j < fs.size(); ++j) {
                f_val = fs(j);
                for (auto i = 0; i < zs.size(); ++i) {
                    z_val = zs(i);
                    u_val = us(i);
                    out_temp(i) = expr.value();
                }
                out.col(j) = out_temp;
            }
        }
    };

}

#endif // VENTUSGEN_PROCESS_SPECTRUM_EXPR_H
