//
// Scaling utilities for turbulence conditioning.
// Provides ts_scaling to apply IEC or Reynolds-stress based velocity scaling.

#ifndef VENTUSGEN_PROCESS_SCALING_SCALING_H
#define VENTUSGEN_PROCESS_SCALING_SCALING_H

#include <array>

#include "iec_specs.h"
#include "reynolds_stress.h"
#include "../common.h"
#include "../../rng/rng.h"
#include "../coherence/base.h"
#include "../grid/grid_topology.h"
#include "../grid/velocity_layout.h"

namespace ventusgen::conditioning {
    inline Status ts_scaling(const InputParameters &inputs, const cpsd::CohCoeffs &coh_coeffs,
                             const grid::GridTopology &grid, const grid::VelocityLayout &velocity_layout,
                             RNG &rng_other,
                             MatrixXr &vel_ts) {

        const auto turb_model = get_turb_model(inputs);

        if (turb_model == TurbModel::ieckai || turb_model == TurbModel::iecvkm) {

            // todo: There is significant duplication here.
            const auto &runtime = inputs.runtime_options;
            const auto& met = inputs.meteorological_boundary_conditions;

            const auto scale_iec = utils::as_int(runtime.scale_iec);

            const IecStandard standard = get_iec_standard(inputs);
            const auto [velocity_class, wind_type] = get_iec_wind(inputs);
            const real_t u_hub = velocity_layout.u_hub;

            real_t sigma_1;
            if (const auto turb_c_opt = utils::as_real_opt(met.iec_turb_c))
                sigma_1 = turb_c_opt.value() / 100.0_r * u_hub;
            else {
                const real_t etm_c = utils::as_real_opt(met.etm_c).value_or(runtime::default_etm_c);
                const auto turb_c_str = utils::as_string(met.iec_turb_c, utils::TextCase::lower);
                const IECTurbClass turb_class = get_iec_turb_class(turb_c_str);
                sigma_1 = cal_iec_sigma_1(standard, velocity_class, turb_class, wind_type, u_hub, etm_c);
            }

            if (turb_model == TurbModel::ieckai) {
                scaling_iec(scale_iec, grid, {sigma_1, 0.8_r * sigma_1, 0.5_r * sigma_1}, coh_coeffs.coh_types, vel_ts);
            } else {
                scaling_iec(scale_iec, grid, {sigma_1, sigma_1, sigma_1}, coh_coeffs.coh_types, vel_ts);
            }

            return {};
        }

        if (
            turb_model == TurbModel::nwtcup ||
            turb_model == TurbModel::smooth ||
            turb_model == TurbModel::wf_upw ||
            turb_model == TurbModel::wf_07d ||
            turb_model == TurbModel::wf_14d ||
            turb_model == TurbModel::usrinp
        ) {
            const auto &non_iec_met = inputs.non_iec_meteorological_boundary_conditions;
            const auto [pc_uw, pc_uv, pc_vw, skip_uw, skip_uv, skip_vw]
                = get_default_reynolds_coeffs(inputs, grid, velocity_layout, rng_other);

            ReynoldsCoeffs reynolds_coeffs{};
            auto resolve_coeff = [](const auto &input_field, const auto &default_val, const auto &default_skip,
                                    auto &out_val, bool &out_skip) {
                const auto opt = utils::as_real_opt(input_field);
                if (opt.has_value()) {
                    out_val = opt.value();
                    out_skip = false;
                } else {
                    const auto str = utils::as_string(input_field, utils::TextCase::lower);
                    if (str == "none") {
                        out_val = 0.0_r;
                        out_skip = true;
                    } else {
                        out_val = default_val;
                        out_skip = default_skip;
                    }
                }
            };

            resolve_coeff(non_iec_met.pc_uw, pc_uw, skip_uw, reynolds_coeffs.pc_uw, reynolds_coeffs.skip_uw);
            resolve_coeff(non_iec_met.pc_uv, pc_uv, skip_uv, reynolds_coeffs.pc_uv, reynolds_coeffs.skip_uv);
            resolve_coeff(non_iec_met.pc_vw, pc_vw, skip_vw, reynolds_coeffs.pc_vw, reynolds_coeffs.skip_vw);

            const auto status = scaling_reynolds_stress(reynolds_coeffs, grid, vel_ts);
            return status;
        }

        return {};
    }
}

#endif // VENTUSGEN_PROCESS_SCALING_SCALING_H
