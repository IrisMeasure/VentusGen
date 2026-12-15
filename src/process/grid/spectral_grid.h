//
// Defines the SpectralGrid type and make_spectral_grid helper for constructing spectral grid parameters.

#ifndef VENTUSGEN_PROCESS_GRID_FREQUENCY_H
#define VENTUSGEN_PROCESS_GRID_FREQUENCY_H

#include "../../core/aliases.h"
#include "../../core/utils.h"
#include "../../math/funcs.h"
#include "../../resolver/specs.h"

namespace ventusgen::grid {
    struct SpectralGrid
    {
        int64 n_out_times {};
        int64 n_times {};
        real_t delta_time {};
        VectorXr freqs {};
        bool periodic {};
    };

    inline SpectralGrid make_spectral_grid(const resolver::GridSpec::Frequency& spec)
    {
        const int64 n_freqs = spec.n_times / 2 + 1;
        const double delta_freq = 1.0 / (static_cast<double>(spec.n_times) * spec.dt);
        const Eigen::VectorXd freqs_dbl = Eigen::VectorXd::LinSpaced(
            n_freqs, 0.0, delta_freq * static_cast<double>(n_freqs - 1));

        return {
            .n_out_times = spec.n_out_times,
            .n_times = spec.n_times,
            .delta_time = spec.dt,
            .freqs = freqs_dbl.cast<real_t>(),
            .periodic = spec.periodic,
        };
    }
}

#endif // VENTUSGEN_PROCESS_GRID_FREQUENCY_H
