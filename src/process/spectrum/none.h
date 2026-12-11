// Model for no turbulence

#ifndef VENTUSGEN_PROCESS_SPECTRUM_NONE_H
#define VENTUSGEN_PROCESS_SPECTRUM_NONE_H

#include "../../core/aliases.h"

namespace ventusgen::cpsd {
    struct NoneSpectrum
    {
        real_t  operator()(const real_t f, const int k) const {
            return 0.0_r;
        }
        void operator()(const real_t f, const int k, VectorXr &out) const {
            out.setZero();
        }
        void operator()(const VectorXr &fs, const int k, Eigen::Ref<MatrixXr> out) const {
            out.setZero();
        }
    };
}

#endif // VENTUSGEN_PROCESS_SPECTRUM_NONE_H
