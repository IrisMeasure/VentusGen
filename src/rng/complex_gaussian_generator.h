//
// Provides UnitGaussianGenerator, CompatGaussianGenerator, and ComplexGaussianGenerator for complex Gaussian sampling.

#ifndef VENTUSGEN_COMPLEX_GAUSSIAN_GENERATOR_H
#define VENTUSGEN_COMPLEX_GAUSSIAN_GENERATOR_H

#include <cassert>
#include <span>

#include "rng.h"
#include "ziggurat.h"

namespace ventusgen {
    template <bool ExactGaussian = true>
    struct UnitGaussianGenerator
    {
        RNG& rng;
        // for multithreaded
        bool multi_threaded;
        MatrixXcr full_buffer{};
        int64 n_batches{};
        int64 batch_size{};

        Ziggurat zig;

        UnitGaussianGenerator(RNG& rng, const int64 n_batches, const int64 batch_size, const bool multi_threaded = false) :
            rng(rng), multi_threaded(multi_threaded), n_batches(n_batches), batch_size(batch_size), zig(rng)
        {
            if (multi_threaded) { fill_full_buffer(); }
        }

        void fill_impl(std::span<complex_t> output)
        {
            for (auto& v : output) {
                if constexpr (ExactGaussian) {
                    // Box-Muller
                    // real_t amp01, arg01;
                    // rng.fill_uniform({&amp01, 1});
                    // rng.fill_uniform({&arg01, 1});
                    // amp01 = std::max(amp01, runtime::normal_min);
                    // const auto amp = std::sqrt(-std::log(amp01));
                    // const auto arg = arg01 * runtime::two_pi;
                    // const auto re = amp * std::cos(arg);
                    // const auto im = amp * std::sin(arg);

                    // Ziggurat
                    const auto re = runtime::inv_sqrt2 * static_cast<real_t>(zig());
                    const auto im = runtime::inv_sqrt2 * static_cast<real_t>(zig());

                    v = {re, im};
                }

                else {
                    real_t arg01;
                    rng.fill_uniform({&arg01, 1});
                    const auto arg = arg01 * runtime::two_pi;
                    const auto re = std::cos(arg);
                    const auto im = std::sin(arg);
                    v = {re, im};
                }
            }
        }

        void fill_full_buffer()
        {
            full_buffer.resize(batch_size, n_batches);
            fill_impl({full_buffer.data(), static_cast<size_t>(full_buffer.size())});
        }

        void fill(std::span<complex_t> output, const int64_t i_batch = 0)
        {
            assert(!multi_threaded || (output.size() == batch_size && i_batch >= 0 && i_batch < n_batches));
            if (multi_threaded) { std::copy_n(full_buffer.data() + i_batch * batch_size, batch_size, output.data()); }
            else { fill_impl(output); }
        }
    };

    struct CompatGaussianGenerator
    {
        RNG& rng;
        MatrixXcr full_buffer{};
        int64 batch_size{};
        int64 n_batches{};

        CompatGaussianGenerator(RNG& rng, const int64 n_batches, const int64 batch_size) :
            rng(rng), batch_size(batch_size), n_batches(n_batches) { fill_full_buffer(); }

        void fill_impl(std::span<complex_t> output)
        {
            for (auto& v : output) {
                real_t arg01;
                rng.fill_uniform({&arg01, 1});
                const auto arg = arg01 * runtime::two_pi;
                const auto re = std::cos(arg);
                const auto im = std::sin(arg);
                v = {re, im};
            }
        }

        void fill_full_buffer()
        {
            full_buffer.resize(n_batches, batch_size);
            fill_impl({full_buffer.data(), static_cast<size_t>(full_buffer.size())});
        }

        void fill(std::span<complex_t> output, const int64_t i_batch)
        {
            assert(output.size() == batch_size && i_batch >= 0 && i_batch < n_batches);
            for (int64 j = 0; j < output.size(); ++j) { output[j] = full_buffer(i_batch, j); }
        }
    };

    using GeneratorVariant = std::variant<
        std::monostate,
        UnitGaussianGenerator<true>,
        UnitGaussianGenerator<false>,
        CompatGaussianGenerator
    >;

    class ComplexGaussianGenerator
    {
    public:
        ComplexGaussianGenerator(RNG& rng, int64 n_batches, int64 batch_size,
                                 const bool compat = true, const bool exact_gaussian = false, const bool multi_threaded = false)
        {
            if (compat) { generator.emplace<CompatGaussianGenerator>(rng, n_batches, batch_size); }
            else if (exact_gaussian) { generator.emplace<UnitGaussianGenerator<true>>(rng, n_batches, batch_size, multi_threaded); }
            else { generator.emplace<UnitGaussianGenerator<false>>(rng, n_batches, batch_size, multi_threaded); }
        }

        void fill(std::span<complex_t> output, int64_t i_batch = 0)
        {
            std::visit([&](auto& gen) { if constexpr (requires { gen.fill(output, i_batch); }) { gen.fill(output, i_batch); } }, generator);
        }

        MatrixXcr* full_buffer()
        {
            return std::visit([&](auto& gen) -> MatrixXcr* {
                if constexpr (requires { gen.full_buffer; }) {
                    return &gen.full_buffer;
                } else {
                    return nullptr;
                }
            }, generator);
        }

    private:
        GeneratorVariant generator;
    };

}

#endif // VENTUSGEN_COMPLEX_GAUSSIAN_GENERATOR_H
