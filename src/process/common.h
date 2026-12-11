//
// Common process declarations for turbulence model selection and atmospheric stability calculations, including get_turb_model, cal_mo_length, cal_coriolis_param, cal_psi_m, cal_ustar_diab, and cal_mixing_layer_depth.

#ifndef VENTUSGEN_PROCESS_COMMON_H
#define VENTUSGEN_PROCESS_COMMON_H

#include "../core/aliases.h"
#include "../core/enums.h"
#include "../io/input/input_parameters.h"

namespace ventusgen {
    TurbModel get_turb_model(const InputParameters& inputs);
    real_t cal_mo_length(real_t zeta, real_t hub_ht);
    real_t cal_coriolis_param(real_t latitude);
    real_t cal_psi_m(real_t zeta);
    real_t cal_ustar_diab(real_t u_ref, real_t z_ref, real_t z0, real_t zeta);
    real_t cal_mixing_layer_depth(real_t ustar, real_t ustar_diab, real_t u_ref, real_t z_ref, real_t z0, real_t fc);
}

#endif // VENTUSGEN_PROCESS_COMMON_H
