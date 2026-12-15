//
// Met derivation implementations.  Moved verbatim from process/common.cpp; the
// InputParameters overload is a compatibility shim for the current call sites and
// disappears together with the process/*.h re-exports (P5).

#include "derive_met.h"

#include <magic_enum/magic_enum.hpp>

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../core/utils.h"
#include "../io/input/input_parameters.h"
#include "../math/funcs.h"

namespace ventusgen::resolver {
    TurbModel get_turb_model(const Met& met)
    {
        return *magic_enum::enum_cast<TurbModel>(
            utils::as_string(met.turb_model, utils::TextCase::lower));
    }

    TurbModel get_turb_model(const InputParameters& inputs)
    {
        return get_turb_model(inputs.meteorological_boundary_conditions);
    }

    real_t cal_mo_length(const real_t zeta, const real_t hub_ht)
    {
        // Mod: Do not use huge
        if (zeta == 0.0) {
            return runtime::pos_inf;
        }
        return hub_ht / zeta;
    }

    real_t cal_coriolis_param(const real_t latitude)
    {
        // Mod: Keep the sign of Coriolis_param here. Take the absolute value when needed.
        return 2.0_r * runtime::omega * std::sin(latitude * runtime::d2r);
    }

    real_t cal_psi_m(const real_t zeta)
    {
        if (zeta >= 0) {
            return -5.0_r * std::min(zeta, 1.0_r);
        }
        const real_t temp = pow_comp<1, 4>(1.0_r - 15.0_r * zeta);
        return 2.0_r * std::log((1.0_r + temp) / 2.0_r) +
                std::log((1.0_r + temp * temp) / 2.0_r) -
                2.0_r * std::atan(temp) +
                0.5_r * runtime::pi;
    }

    real_t cal_ustar_diab(const real_t u_ref, const real_t z_ref, const real_t z0, const real_t zeta)
    {
        const real_t psi_m = cal_psi_m(zeta);
        return (0.4_r * u_ref) / (std::log(z_ref / z0) - psi_m);
    }

    real_t cal_mixing_layer_depth(const real_t ustar, const real_t ustar_diab, const real_t u_ref,
        const real_t z_ref, const real_t z0, const real_t fc)
    {
        if (ustar < ustar_diab) {
            return 0.04_r * u_ref / (1.0e-4_r * std::log10(z_ref / z0));
        }
        return ustar / (6.0_r * fc);
    }
}
