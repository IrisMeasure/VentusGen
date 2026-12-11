// Calculates the complex Fourier coefficients for a single wind component.
// This is the heart of the Veers/Sandia method: for each frequency, I build a
// coherence matrix, do a Cholesky (LLT) decomposition, and multiply it by
// random Gaussian phases to get correlated spectral amplitudes.
//
// The main entry point `cal_unit_fourier_coeffs_comp` handles the multi-threading.
// It splits the frequency range across threads, where each thread gets its own
// local matrices and LLT solver to avoid data races and skip reallocations.
//
// I also short-circuit degenerate cases here (e.g., CohModel::none), where we
// skip the heavy matrix math and just grab the random Gaussian variables directly.

#ifndef VENTUSGEN_PROCESS_KERNEL_FOURIER_COEFFS_H
#define VENTUSGEN_PROCESS_KERNEL_FOURIER_COEFFS_H

#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../rng/rng.h"
#include "../../rng/complex_gaussian_generator.h"
#include "../coherence/coh_lookup.h"
#include "../coherence/coh_matrix_builder.h"
#include "../coherence/degeneracy_checker.h"
#include "../grid/spectral_grid.h"
#include "../grid/grid_topology.h"
#include "../../core/runtime_context.h"

namespace ventusgen::cpsd {
    inline Status cal_unit_fourier_coeffs_impl(
        const CompCohCoeffs& comp_coh_coeffs,
        const CohLookup& lookup,
        const real_t f,
        const VectorXcr& random_polars,
        MatrixXr& coh,
        MatrixXr& rr_coh_buffer,
        Eigen::LLT<Eigen::Ref<MatrixXr>>& llt,
        Eigen::Ref<VectorXcr> fourier_coeffs
    )
    {
        build_coh_matrix(f, comp_coh_coeffs, lookup, rr_coh_buffer, coh);

        llt.compute(coh);
        const bool success = llt.info() == Eigen::Success;
        if (!success) {
            return {
                Severity::fatal, fmt::format(
                    "The coherence matrix for the {}-component at frequency {:.4f} Hz is not positive definite. Cholesky Decomposition failed.",
                    comp_char[comp_coh_coeffs.wind_comp], f)
            };
        }

        fourier_coeffs.noalias() = coh.triangularView<Eigen::Lower>() * random_polars;
        return {};
    }

    inline Result<MatrixXcr> cal_unit_fourier_coeffs_comp(const CompCohCoeffs& comp_coh_coeffs,
                                                          const grid::SpectralGrid& spectral_grid,
                                                          const grid::GridTopology& grid,
                                                          RNG& rng,
                                                          const RuntimeContext run_ctx)
    {
        const auto compat = run_ctx.ts_compat;
        const auto n_threads = run_ctx.parallelism;
        const auto excat_gaussian = run_ctx.exact_gaussian;

        const auto& freqs = spectral_grid.freqs;
        const real_t min_freq = freqs(1);

        const int64 n_freqs = freqs.size();
        const int64 nyquist_idx = n_freqs - 1;
        const int64 n_points = grid.get_num_points(PointType::all);

        MatrixXcr fourier_coeffs(n_points, n_freqs);
        fourier_coeffs.col(dc_idx).setZero();
        fourier_coeffs.col(nyquist_idx).setZero();

        const int64 total_tasks = nyquist_idx - 1;
        const auto actual_threads = utils::get_actual_threads(n_threads, total_tasks);
        auto cg_generator = ComplexGaussianGenerator(rng, n_freqs - 1, n_points, compat, excat_gaussian, actual_threads > 1);

        if (comp_coh_coeffs.coh_type == CohModel::none || check_degeneracy(min_freq, comp_coh_coeffs, grid)) {
            for (int64 idx_freq = 1; idx_freq < nyquist_idx; ++idx_freq) {
                cg_generator.fill({fourier_coeffs.col(idx_freq).data(), static_cast<size_t>(fourier_coeffs.rows())}, idx_freq - 1);
            }
            return Result<MatrixXcr>::success(std::move(fourier_coeffs));
        }

        const CohLookup coh_lookup(grid, comp_coh_coeffs);

        // ================= Multi-threaded parallel region begins =================

        std::vector<std::jthread> threads;
        std::atomic error_occurred{false};
        std::string error_message;
        std::mutex msg_mutex;
        const auto stride = static_cast<int64>(actual_threads); // Number of threads T
        auto worker = [&](const int64 start_idx, const int64 end_idx) {
            if (error_occurred.load()) return;
            MatrixXr local_coh(n_points, n_points);
            MatrixXr local_rr_coh_buffer(grid.get_num_y(), grid.get_num_z());
            VectorXcr local_random_polars(n_points);
            Eigen::LLT<Eigen::Ref<MatrixXr>> local_llt(local_coh);
            // Key: use stride, i.e., the number of threads T, as the step size
            for (int64 idx_freq = start_idx; idx_freq < end_idx; idx_freq += stride) {
                if (error_occurred.load()) return;
                const auto f = freqs(idx_freq);
                cg_generator.fill(
                    {local_random_polars.data(), static_cast<size_t>(local_random_polars.size())},
                    idx_freq - 1);
                Status status = cal_unit_fourier_coeffs_impl(
                    comp_coh_coeffs,
                    coh_lookup,
                    f,
                    local_random_polars,
                    local_coh,
                    local_rr_coh_buffer,
                    local_llt,
                    fourier_coeffs.col(idx_freq)
                );
                if (!status) {
                    {
                        std::lock_guard lock(msg_mutex);
                        if (!error_occurred.load()) {
                            error_occurred.store(true);
                            error_message = std::move(status).message();
                        }
                    }
                    return;
                }
            }
        };
        // Interleaved partitioning: thread t handles first_idx + t, first_idx + t + T, first_idx + t + 2T ...
        for (unsigned int t = 0; t < actual_threads; ++t) {
            int64 start = 1 + static_cast<int64>(t);
            if (start >= nyquist_idx) break;
            threads.emplace_back(worker, start, nyquist_idx);
        }
        for (auto& t : threads) { if (t.joinable()) { t.join(); } }
        if (error_occurred.load()) { return Result<MatrixXcr>::error(error_message); }

        // ================= Multi-threaded parallel region ends =================

        return Result<MatrixXcr>::success(std::move(fourier_coeffs));
    }
}

#endif // VENTUSGEN_PROCESS_KERNEL_FOURIER_COEFFS_H
