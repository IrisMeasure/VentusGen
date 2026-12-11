//
// Defines the SpectralGrid type and make_spectral_grid helper for constructing spectral grid parameters.

#ifndef VENTUSGEN_PROCESS_GRID_FREQUENCY_H
#define VENTUSGEN_PROCESS_GRID_FREQUENCY_H

#include "../common.h"
#include "../../core/aliases.h"
#include "../../core/utils.h"
#include "../../io/input/input_parameters.h"
#include "../../math/funcs.h"
#include "../profiles/profiles.h"

namespace ventusgen::grid {
    struct SpectralGrid
    {
        int64 n_out_times {};
        int64 n_times {};
        real_t delta_time {};
        VectorXr freqs {};
        bool periodic {};
    };

    inline SpectralGrid make_spectral_grid(const InputParameters& inputs, const profile::Profile& prof)
    {
        const auto& model = inputs.turbine_model_specifications;
        const auto time_step = utils::as_real(model.time_step);
        const auto analysis_time = utils::as_real(model.analysis_time);

        const auto usable_time_opt = utils::as_real_opt(model.usable_time);
        const auto periodic = !usable_time_opt.has_value();
        const auto usable_time = usable_time_opt.value_or(analysis_time);

        int64 n_times;
        int64 n_out_times;

        if (periodic) {
            auto temp_n_times = static_cast<int64>(std::ceil(analysis_time / time_step));
            temp_n_times = (temp_n_times - 1) / 2 + 1;
            n_out_times = 2 * psf(temp_n_times, 9, false);
            n_times = n_out_times;
        }
        else {
            const auto z_hub = utils::as_real(model.hub_ht);
            const auto u_hub = prof(z_hub);
            const auto grid_width = utils::as_real(model.grid_width);
            n_out_times = static_cast<int64>(std::ceil((usable_time + grid_width / u_hub) / time_step));
            int64 temp_n_times = std::max(static_cast<int64>(std::ceil(analysis_time / time_step)), n_out_times);
            temp_n_times = (temp_n_times - 1) / 2 + 1;
            n_times = 2 * psf(temp_n_times, 9, false);
        }

        const int64 n_freqs = n_times / 2 + 1;
        const double delta_freq = 1.0 / (static_cast<double>(n_times) * time_step);
        const Eigen::VectorXd freqs_dbl = Eigen::VectorXd::LinSpaced(n_freqs, 0.0, delta_freq * static_cast<double>(n_freqs - 1));

        return {
            .n_out_times = n_out_times,
            .n_times = n_times,
            .delta_time = time_step,
            .freqs = freqs_dbl.cast<real_t>(),
            .periodic = periodic,
        };
    }
}

#endif // VENTUSGEN_PROCESS_GRID_FREQUENCY_H
