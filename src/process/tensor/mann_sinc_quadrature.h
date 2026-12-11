//
// Deterministic mode-aligned composite Gauss-Legendre rule for the Mann sinc
// correction.
//
// The CPU and CUDA tensor paths share the nodes, the panel edges and the loop
// order, so both backends evaluate the same sum and only differ by
// floating-point rounding.  An adaptive recurrence (the previous CPU rule) or a
// different fixed rule (the previous CUDA rule, a sinc^2-quantile table) made the
// two backends disagree by up to ~1e-2 relative on low-k modes.
//
// Panels follow the |kx| scale: the integrand varies fastest where the shifted
// wavenumber passes -kx, so the edges are placed at center +- |kx| * 2^level.
// This keeps the number of panels independent of the box aspect ratio Lx/Ly,
// which is the case that matters (Lx >> Ly ~ Lz for typical turbulence boxes).

#ifndef VENTUSGEN_PROCESS_TENSOR_MANN_SINC_QUADRATURE_H
#define VENTUSGEN_PROCESS_TENSOR_MANN_SINC_QUADRATURE_H

#include "../../core/aliases.h"
#include "../../core/constants.h"
#include "../../math/integral.h"

#if defined(__CUDACC__)
#define VENTUSGEN_MANN_HD __host__ __device__
#else
#define VENTUSGEN_MANN_HD
#endif

namespace ventusgen::tensor::sinc_quadrature
{
    // n-point Gauss-Legendre on [-1, 1]: exact for polynomials up to degree
    // 2n - 1.  The nodes and weights are generated at compile time by
    // math/integral.h instead of being spelled out here, so the rule has a
    // single definition and is shared by the CPU and CUDA paths.
    inline constexpr int order = n_mann_sinc_gl;
    static_assert(order == 8, "the scalar table below is written for 8 points");

    namespace detail
    {
        // The generator is host-only (std::array's constexpr operators are not
        // __device__), so materialise its result once at namespace scope and
        // rebuild a plain array inside the accessors below.  nvcc rejects
        // namespace-scope arrays in device code, and warns when device code
        // indexes a host-only constexpr std::array.
        inline constexpr auto table = integral::gauss_legendre_nodes_weights<order>();

        inline constexpr real_t node_0 = table.nodes[0];
        inline constexpr real_t node_1 = table.nodes[1];
        inline constexpr real_t node_2 = table.nodes[2];
        inline constexpr real_t node_3 = table.nodes[3];
        inline constexpr real_t node_4 = table.nodes[4];
        inline constexpr real_t node_5 = table.nodes[5];
        inline constexpr real_t node_6 = table.nodes[6];
        inline constexpr real_t node_7 = table.nodes[7];

        inline constexpr real_t weight_0 = table.weights[0];
        inline constexpr real_t weight_1 = table.weights[1];
        inline constexpr real_t weight_2 = table.weights[2];
        inline constexpr real_t weight_3 = table.weights[3];
        inline constexpr real_t weight_4 = table.weights[4];
        inline constexpr real_t weight_5 = table.weights[5];
        inline constexpr real_t weight_6 = table.weights[6];
        inline constexpr real_t weight_7 = table.weights[7];
    }

    VENTUSGEN_MANN_HD inline constexpr real_t node(const int index)
    {
        constexpr real_t values[order] = {
            detail::node_0, detail::node_1, detail::node_2, detail::node_3,
            detail::node_4, detail::node_5, detail::node_6, detail::node_7,
        };
        return values[index];
    }

    VENTUSGEN_MANN_HD inline constexpr real_t weight(const int index)
    {
        constexpr real_t values[order] = {
            detail::weight_0, detail::weight_1, detail::weight_2, detail::weight_3,
            detail::weight_4, detail::weight_5, detail::weight_6, detail::weight_7,
        };
        return values[index];
    }

    // Two domain ends, the feature centre, and eight doubling levels on each
    // side: 19 distinct edges at most.
    inline constexpr int max_edges = 24;
    inline constexpr int max_levels = 8;

    // Writes the sorted, deduplicated panel edges for one dimension and returns
    // how many were written.  `half` is the domain half-width (2*pi/L),
    // `center` the wavenumber where the shifted wave number vanishes (-k_par)
    // and `step` the fastest scale of the integrand (|kx|; 0 falls back to a
    // single wide panel, which is enough because that integrand is smooth).
    VENTUSGEN_MANN_HD inline int make_edges(const real_t half, const real_t center, const real_t step,
                                            real_t* edges)
    {
        const real_t centre = center < -half ? -half : (center > half ? half : center);

        int n = 0;
        edges[n++] = -half;
        edges[n++] = centre;
        edges[n++] = half;

        if (step > 0.0_r) {
            real_t reach = step;
            for (int level = 0; level < max_levels && reach <= 4.0_r * half && n + 2 <= max_edges; ++level) {
                const real_t lo = centre - reach;
                const real_t hi = centre + reach;
                if (lo > -half) { edges[n++] = lo; }
                if (hi < half) { edges[n++] = hi; }
                reach *= 2.0_r;
            }
        }

        // Insertion sort (max 19 entries) and drop duplicates / near-duplicates.
        for (int i = 1; i < n; ++i) {
            const real_t value = edges[i];
            int j = i - 1;
            while (j >= 0 && edges[j] > value) {
                edges[j + 1] = edges[j];
                --j;
            }
            edges[j + 1] = value;
        }

        const real_t min_gap = half * 1e-6_r;
        int kept = 1;
        for (int i = 1; i < n; ++i) {
            if (edges[i] - edges[kept - 1] > min_gap) { edges[kept++] = edges[i]; }
        }
        return kept;
    }
}

#endif // VENTUSGEN_PROCESS_TENSOR_MANN_SINC_QUADRATURE_H
