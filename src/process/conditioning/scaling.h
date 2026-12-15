//
// Scaling utilities for turbulence conditioning.
// Applies the IEC or Reynolds-stress target values to the sampled field.  The
// values themselves are resolved in src/resolver; the three PC sign draws stay
// here because they consume the input-time RNG stream at a fixed position.

#ifndef VENTUSGEN_PROCESS_SCALING_SCALING_H
#define VENTUSGEN_PROCESS_SCALING_SCALING_H

#include <cmath>
#include <optional>

#include "iec_specs.h"
#include "reynolds_stress.h"
#include "../../core/constants.h"
#include "../../resolver/iec.h"
#include "../../resolver/specs.h"
#include "../../rng/rng.h"
#include "../coherence/base.h"
#include "../grid/grid_topology.h"

namespace ventusgen::conditioning {
    inline Status ts_scaling(const resolver::ScalingSpec &scaling, const resolver::ModelSpec &model,
                             const std::optional<resolver::IecSpec> &iec,
                             const std::optional<resolver::ReynoldsSpec> &reynolds, const real_t u_hub,
                             const cpsd::CohCoeffs &coh_coeffs, const grid::GridTopology &grid,
                             RNG &rng_other, MatrixXr &vel_ts) {

        const auto turb_model = model.turb_model;

        if (turb_model == TurbModel::ieckai || turb_model == TurbModel::iecvkm) {
            // A numeric [IECturbc] short-circuits inside this pure function, so
            // the EWM family no longer needs the key to be present.
            const real_t sigma_1 = resolver::cal_iec_sigma_1(iec.value(), u_hub);

            if (turb_model == TurbModel::ieckai) {
                scaling_iec(scaling.scale_iec, grid, {sigma_1, 0.8_r * sigma_1, 0.5_r * sigma_1},
                            coh_coeffs.coh_types, vel_ts);
            } else {
                scaling_iec(scaling.scale_iec, grid, {sigma_1, sigma_1, sigma_1},
                            coh_coeffs.coh_types, vel_ts);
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
            const auto &spec = reynolds.value();
            ReynoldsCoeffs reynolds_coeffs{};
            reynolds_coeffs.skip_uw = spec.uw.skip;
            reynolds_coeffs.skip_uv = spec.uv.skip;
            reynolds_coeffs.skip_vw = spec.vw.skip;

            // Exactly three uniforms, uw -> uv -> vw, with no other draw in
            // between: the stream position is part of the output contract.
            real_t random_sign;

            // pc_uw
            rng_other.fill_uniform(&random_sign, 1);
            real_t pc_uw = spec.uw.magnitude;
            if (spec.uw.from_default) {
                switch (turb_model) {
                case TurbModel::nwtcup: {
                    if (pc_uw > 0.0_r) {
                        const auto sign_prob = 0.765_r + 0.57_r / runtime::pi * std::atan(
                                                   0.88356_r * std::log(pc_uw) + 2.47668_r);
                        pc_uw = random_sign <= sign_prob ? -pc_uw : pc_uw;
                    }
                    break;
                }
                case TurbModel::wf_14d: {
                    // The threshold keeps the unsuffixed literal of the original
                    // expression: in a single-precision build it compares against
                    // the double value, not the rounded float one.
                    pc_uw = random_sign > 0.9937 ? pc_uw : -pc_uw;
                    break;
                }
                case TurbModel::usrinp: {
                    pc_uw = 0.0_r;
                    reynolds_coeffs.skip_uw = true;
                    break;
                }
                default: {
                    pc_uw = -pc_uw;
                    break;
                }
                }
            }
            reynolds_coeffs.pc_uw = pc_uw;

            // pc_uv
            rng_other.fill_uniform(&random_sign, 1);
            real_t pc_uv = spec.uv.magnitude;
            if (spec.uv.from_default) {
                switch (turb_model) {
                case TurbModel::nwtcup: {
                    if (pc_uv > 0.0_r) {
                        const auto sign_prob = 0.33_r + 0.64_r / runtime::pi * std::atan(
                                                   -0.374775_r * std::log(pc_uv) - 0.205681_r);
                        pc_uv = random_sign <= sign_prob ? -pc_uv : pc_uv;
                    }
                    break;
                }
                case TurbModel::wf_upw: {
                    if (random_sign < 0.7315_r) { pc_uv = -pc_uv; }
                    break;
                }
                case TurbModel::wf_07d: {
                    if (random_sign < 0.7355_r) { pc_uv = -pc_uv; }
                    break;
                }
                case TurbModel::wf_14d: {
                    if (random_sign < 0.4423_r) { pc_uv = -pc_uv; }
                    break;
                }
                default: {
                    pc_uv = 0.0_r;
                    reynolds_coeffs.skip_uv = true;
                    break;
                }
                }
            }
            reynolds_coeffs.pc_uv = pc_uv;

            // pc_vw
            rng_other.fill_uniform(&random_sign, 1);
            real_t pc_vw = spec.vw.magnitude;
            if (spec.vw.from_default) {
                switch (turb_model) {
                case TurbModel::nwtcup: {
                    if (pc_vw > 0.0_r) {
                        const auto sign_prob = 0.725_r + 0.65_r / runtime::pi * std::atan(
                                                   0.654886_r * std::log(pc_vw) + 1.777198_r);
                        pc_vw = random_sign <= sign_prob ? -pc_vw : pc_vw;
                    }
                    break;
                }
                case TurbModel::wf_upw: {
                    if (random_sign < 0.3139_r) { pc_vw = -pc_vw; }
                    break;
                }
                case TurbModel::wf_07d: {
                    if (random_sign < 0.0982_r) { pc_vw = -pc_vw; }
                    break;
                }
                case TurbModel::wf_14d: {
                    if (random_sign < 0.8436_r) { pc_vw = -pc_vw; }
                    break;
                }
                default: {
                    pc_vw = 0.0_r;
                    reynolds_coeffs.skip_vw = true;
                    break;
                }
                }
            }
            reynolds_coeffs.pc_vw = pc_vw;

            return scaling_reynolds_stress(reynolds_coeffs, grid, vel_ts);
        }

        return {};
    }
}

#endif // VENTUSGEN_PROCESS_SCALING_SCALING_H
