add_library(ventus_process STATIC
        proc.h

        coherence/base.h
        coherence/coh_matrix_builder.h
        coherence/degeneracy_checker.h
        coherence/coh_lookup.h
        coherence/coherence.h

        grid/grid_topology.h
        grid/spectral_grid.h
        grid/velocity_layout.h

        kernel/fourier_coeffs.h
        conditioning/affine.h
        kernel/time_series.h
        kernel/kernel.h

        profiles/uniform.h
        profiles/log.h
        profiles/pl.h
        profiles/iec.h
        profiles/api.h
        profiles/usr.h
        profiles/base.h
        profiles/profiles.h

        conditioning/iec_specs.h
        conditioning/reynolds_stress.h
        conditioning/conditioning.h

        spectrum/base.h
        spectrum/spectrum.h
        spectrum/smooth.h
        spectrum/ieckai.h
        spectrum/api.h
        spectrum/iecvkm.h
        spectrum/none.h
        spectrum/nwtcup.h
        spectrum/wf_dw.h
        spectrum/wf_upw.h
        spectrum/usrinp.h
        spectrum/expr.h
        coherence/coherence.cpp
        profiles/profiles.cpp

        grid/tensor_grid.h
        tensor/mann.h
        tensor/mann_sinc_quadrature.h
        kernel/time_series_tensor.h
        tensor/tensor.h
        tensor/none.h
        conditioning/conditioning.h
        kernel/coh_solver.h
)

target_include_directories(ventus_process PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# The input derivation (IEC + met) lives in src/resolver; the process headers here
# consume only the resolved specs and never the raw input tables.
target_link_libraries(ventus_process PUBLIC ventus_resolver)