//
// Constructs spatial coherence coefficients for the wind components.
// The main function make_coh_coeffs determines coherence models, exponents,
// and decrement/offset values from input parameters and the wind profile.

#include "coherence.h"

#include <magic_enum/magic_enum.hpp>

#include "base.h"
#include "../iec_common.h"
#include "../spec_related.h"
#include "../../core/aliases.h"
#include "../../core/enums.h"
#include "../../io/input/input_parameters.h"
#include "../profiles/profiles.h"
#include "../core/utils.h"

namespace ventusgen::cpsd {
    CohCoeffs make_coh_coeffs(const InputParameters& inputs, const profile::Profile& prof)
    {
        const auto& model = inputs.turbine_model_specifications;
        const auto z_hub = utils::as_real(model.hub_ht);
        const real_t u_hub = prof(z_hub);
        const real_t u10 = prof(10.0_r);

        const auto& coh_params = inputs.spatial_coherence_parameters;
        const auto turb_model = get_turb_model(inputs);
        std::array<CohModel, wind_comps> coh_types = set_default_coh_models(turb_model);

        auto assign_coh_type = [](const size_t index, const auto& member, std::array<CohModel, wind_comps> &coh_t) {
            const auto mod_str = utils::as_string(member);
            if (const auto sc_mod = magic_enum::enum_cast<CohModel>(mod_str, magic_enum::case_insensitive);
                sc_mod.has_value()) {
                coh_t[index] = sc_mod.value();
            }
        };

        assign_coh_type(u_comp, coh_params.sc_mod1, coh_types);
        assign_coh_type(v_comp, coh_params.sc_mod2, coh_types);
        assign_coh_type(w_comp, coh_params.sc_mod3, coh_types);

        const real_t coh_exp = utils::as_real_opt(coh_params.coh_exp).value_or(0.0_r);

        const auto iec_standard = get_iec_standard(inputs);
        real_t rich_no = utils::as_real_opt(inputs.non_iec_meteorological_boundary_conditions.rich_no).value_or(0.0_r);
        rich_no = process_rich_no(turb_model, rich_no);
        auto [decrements, offsets] = set_default_dec_offset(turb_model, iec_standard, z_hub, u_hub, rich_no);

        auto assign_coeffs = [](const size_t index, const auto& member,
            std::array<real_t, wind_comps> &dec, std::array<real_t, wind_comps> &offset) {
            if (const auto member_opt = utils::as_array_opt(member); member_opt.has_value()) {
                dec[index] = member_opt.value()[0];
                offset[index] = member_opt.value()[1];
            }
        };

        assign_coeffs(u_comp, coh_params.inc_dec1, decrements, offsets);
        assign_coeffs(v_comp, coh_params.inc_dec2, decrements, offsets);
        assign_coeffs(w_comp, coh_params.inc_dec3, decrements, offsets);

        // todo: TurbSim API's CohDec also depend on the IEC version.
        return {.coh_types=coh_types, .decrements=decrements, .offsets=offsets, .coh_exp=coh_exp, .u_hub=u_hub, .u10=u10};
    }
}
