// Some useful integral methods.

#ifndef VENTUSGEN_LEGENDRE_H
#define VENTUSGEN_LEGENDRE_H

#include <array>

namespace ventusgen::integral {
    // SimpsonRange and adaptive_quadrature(_2d) functions are directly translated from Mann.rs by AI, with some modifications.
    template <typename T>
    struct SimpsonRange
    {
        real_t a, m, b;
        T fa, fm, fb;
        size_t depth;
    };

    template <typename T, typename F>
    auto adaptive_quadrature(F&& func, const real_t a, const real_t b,
                             const real_t tol = runtime::atol,
                             const size_t min_depth = 2,
                             const size_t max_depth = 20)
    {
        T sum {};
        constexpr bool is_eigen_obj = std::is_base_of_v<Eigen::EigenBase<std::decay_t<T>>, std::decay_t<T>>;
        if constexpr (is_eigen_obj) { sum.setZero(); }

        std::vector<SimpsonRange<T>> stack;

        real_t m = 0.5_r * (a + b);
        stack.push_back({a, m, b, func(a), func(m), func(b), 1});

        while (!stack.empty()) {
            auto [as, ms, bs, fa_s, fm_s, fb_s, depth] = stack.back();
            stack.pop_back();

            // Simpson's 1/3 rule for this subinterval
            T I1 = (bs - as) / 6.0f * (fa_s + 4.0f * fm_s + fb_s);

            real_t m1 = 0.5f * (as + ms);
            real_t m3 = 0.5f * (ms + bs);
            T fm1 = func(m1);
            T fm3 = func(m3);

            // Composite Simpson on two subintervals (equivalent to trapezoidal composition)
            T I2 = (bs - as) / 12.0f * (fa_s + 4.0f * fm1 + 2.0f * fm_s + 4.0f * fm3 + fb_s);

            // Error estimate: check max absolute element error
            real_t err;
            if constexpr (is_eigen_obj) {
                err = (I2 - I1).array().abs().maxCoeff();
            } else {
                err = std::abs(I2 - I1);
            }

            if (depth >= min_depth && err < 15.0f * tol) { sum += I2; }
            else if (depth >= max_depth) {
                // Maximum depth reached — accept result anyway to avoid infinite loop
                sum += I2;
            }
            else {
                stack.push_back({as, m1, ms, fa_s, fm1, fm_s, depth + 1});
                stack.push_back({ms, m3, bs, fm_s, fm3, fb_s, depth + 1});
            }
        }
        return sum;
    }

    template <typename T, typename F>
    auto adaptive_quadrature_2d(F&& func,
                                const real_t x0, const real_t x1,
                                const real_t y0, const real_t y1,
                                const real_t tol = runtime::atol,
                                const size_t min_depth = 2, const size_t max_depth = 20)
    {
        // g(x) = ∫ f(x,y) dy
        auto g = [&](float x) -> T {
            auto f_y = [&](float y) { return func(x, y); };
            return adaptive_quadrature<T>(f_y, y0, y1, tol, min_depth, max_depth);
        };

        return adaptive_quadrature<T>(g, x0, x1, tol, min_depth, max_depth);
    }

    consteval double cos_approx(const double x)
    {
        const double x2 = x * x;
        const double x4 = x2 * x2;
        const double x6 = x4 * x2;
        const double x8 = x4 * x4;
        const double x10 = x8 * x2;
        const double x12 = x10 * x2;
        return 1.0 - x2 / 2.0 + x4 / 24.0 - x6 / 720.0 + x8 / 40320.0 - x10 / 3628800.0 + x12 / 479001600.0;
    }

    consteval double abs_val(const double x) { return x < 0 ? -x : x; }

    template <int N>
    consteval auto legendre_value_and_derivative(double x)
    {
        double P_nm1 = 1.0; // P_0
        double P_n = x; // P_1
        double dP_nm1 = 0.0; // P'_0
        double dP_n = 1.0; // P'_1

        if constexpr (N == 0) return std::pair<double, double>{P_nm1, dP_nm1};
        if constexpr (N == 1) return std::pair<double, double>{P_n, dP_n};

        for (int n = 1; n < N; ++n) {
            double P_np1 = ((2.0 * n + 1.0) * x * P_n - n * P_nm1) / (n + 1.0);
            double dP_np1 = ((2.0 * n + 1.0) * (P_n + x * dP_n) - n * dP_nm1) / (n + 1.0);
            P_nm1 = P_n;
            P_n = P_np1;
            dP_nm1 = dP_n;
            dP_n = dP_np1;
        }
        return std::pair<double, double>{P_n, dP_n};
    }

    // ---------- Insertion sort (usable in constexpr) ----------
    template <typename T, size_t N>
    consteval void insertion_sort(std::array<T, N>& arr)
    {
        for (size_t i = 1; i < N; ++i) {
            T key = arr[i];
            size_t j = i;
            while (j > 0 && arr[j - 1] > key) {
                arr[j] = arr[j - 1];
                --j;
            }
            arr[j] = key;
        }
    }

    template <int Order = 8>
    struct LegendreTables
    {
        std::array<real_t, Order> nodes;
        std::array<real_t, Order> weights;
    };

    template <int Order>
    consteval LegendreTables<Order> gauss_legendre_nodes_weights()
    {
        static_assert(Order >= 1, "N must be at least 1");
        // Solve the nodes and form the weights in double, and convert to real_t
        // only at the end.  Rounding the nodes to real_t before evaluating
        // P'(x) perturbs the weights by about one ulp of x times P''/P', which
        // is ~6e-7 relative for Order = 8.
        std::array<double, Order> nodes{};
        LegendreTables<Order> table{};

        constexpr double pi = fp64::pi;

        // Use cosine approximation as initial guess (classic formula)
        for (int i = 0; i < Order; ++i) {
            double x0 = cos_approx(pi * (i + 0.75) / (Order + 0.5));
            double x = x0;
            // Newton iteration; increase iteration count to ensure convergence
            for (int iter = 0; iter < 20; ++iter) {
                auto [P, dP] = legendre_value_and_derivative<Order>(x);
                double dx = P / dP;
                x -= dx;
                if (abs_val(dx) < 1e-15) break;
            }
            nodes[i] = x;
        }

        insertion_sort(nodes);

        for (int i = 0; i < Order; ++i) {
            auto [P, dP] = legendre_value_and_derivative<Order>(nodes[i]);
            table.nodes[i] = nodes[i];
            table.weights[i] = 2.0 / ((1.0 - nodes[i] * nodes[i]) * dP * dP);
        }

        return table;
    }

    template <int Order>
    consteval LegendreTables<Order> gauss_legendre_nodes_weights_01()
    {
        auto [nodes_std, weights_std] = gauss_legendre_nodes_weights<Order>();
        std::array<real_t, Order> nodes_01{};
        std::array<real_t, Order> weights_01{};
        for (int i = 0; i < Order; ++i) {
            nodes_01[i] = 0.5 * (nodes_std[i] + 1.0);
            weights_01[i] = 0.5 * weights_std[i];
        }
        return {nodes_01, weights_01};
    }

    template <typename T, typename F, int Order = 8, int LowerLimit = -1>
        requires (requires(F f, real_t a) {
            { f(a) } -> std::convertible_to<T>;
        }) && (LowerLimit == 0 || LowerLimit == -1)
    constexpr T legendre_integral(F&& func)
    {
        T sum{};
        if constexpr (std::is_base_of_v<Eigen::EigenBase<std::decay_t<T>>, std::decay_t<T>>) { sum.setZero(); }

        if constexpr (LowerLimit == -1) {
            constexpr auto table = gauss_legendre_nodes_weights<Order>();
            constexpr auto nodes = table.nodes;
            constexpr auto weights = table.weights;
            for (int i = 0; i < Order; ++i) { sum += weights[i] * func(nodes[i]); }
        }
        else {
            constexpr auto table = gauss_legendre_nodes_weights_01<Order>();
            constexpr auto nodes = table.nodes;
            constexpr auto weights = table.weights;
            for (int i = 0; i < Order; ++i) { sum += weights[i] * func(nodes[i]); }
        }
        return sum;
    }

    template <typename T, typename F, int Order = 8, int LowerLimit = -1>
        requires (requires(F f, real_t a, real_t b) {
            { f(a, b) } -> std::convertible_to<T>;
        }) && (LowerLimit == 0 || LowerLimit == -1)
    constexpr T legendre_integral_2d(F&& func)
    {
        T sum{};

        if constexpr (std::is_base_of_v<Eigen::EigenBase<std::decay_t<T>>, std::decay_t<T>>) { sum.setZero(); }

        if constexpr (LowerLimit == -1) {
            constexpr auto table = gauss_legendre_nodes_weights<Order>();
            constexpr auto nodes = table.nodes;
            constexpr auto weights = table.weights;
            for (int i = 0; i < Order; ++i) { for (int j = 0; j < Order; ++j) { sum += weights[i] * weights[j] * func(nodes[i], nodes[j]); } }
        }
        else {
            constexpr auto table = gauss_legendre_nodes_weights_01<Order>();
            constexpr auto nodes = table.nodes;
            constexpr auto weights = table.weights;
            for (int i = 0; i < Order; ++i) { for (int j = 0; j < Order; ++j) { sum += weights[i] * weights[j] * func(nodes[i], nodes[j]); } }
        }

        return sum;
    }

    template <typename T, typename F, int Order = 8>
        requires (requires(F f, real_t a) { { f(a) } -> std::convertible_to<T>; })
    constexpr T legendre_integral_override(F&& func, const LegendreTables<Order>& table)
    {
        T sum{};
        if constexpr (std::is_base_of_v<Eigen::EigenBase<std::decay_t<T>>, std::decay_t<T>>) { sum.setZero(); }
        const auto& nodes = table.nodes;
        const auto& weights = table.weights;
        for (int i = 0; i < Order; ++i) { sum += weights[i] * func(nodes[i]); }
        return sum;
    }

    template <typename T, typename F, int Order = 8>
        requires (requires(F f, real_t a, real_t b){ { f(a, b) } -> std::convertible_to<T>; })
    constexpr T legendre_integral_2d_override(F&& func, const LegendreTables<Order>& table_x, const LegendreTables<Order>& table_y)
    {
        T sum{};
        if constexpr (std::is_base_of_v<Eigen::EigenBase<std::decay_t<T>>, std::decay_t<T>>) { sum.setZero(); }
        const auto& nodes_x = table_x.nodes;
        const auto& weights_x = table_x.weights;
        const auto& nodes_y = table_y.nodes;
        const auto& weights_y = table_y.weights;

        for (int i = 0; i < Order; ++i) { for (int j = 0; j < Order; ++j) { sum += weights_x[i] * weights_y[j] * func(nodes_x[i], nodes_y[j]); } }
        return sum;
    }
}

#endif // VENTUSGEN_LEGENDRE_H
