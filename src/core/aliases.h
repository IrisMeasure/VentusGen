// Global type aliases.
// Also handles the float/double toggle via `real_t` and adds a few custom literals.

#ifndef VENTUSGEN_CORE_ALIASES_H
#define VENTUSGEN_CORE_ALIASES_H

#include <complex>
#include <cstdint>
#include <variant>
#include <vector>

#include <Eigen/Core>

namespace ventusgen {

#ifdef USE_DOUBLE
    using real_t = double;
#else
    using real_t = float;
#endif

    using complex_t = std::complex<real_t>;

    using int32 = std::int32_t;
    using int64 = std::int64_t;
    using vec1d = std::vector<double>;

    using VectorXr = Eigen::Matrix<real_t, Eigen::Dynamic, 1>;
    using Vector2r = Eigen::Matrix<real_t, 2, 1>;
    using Vector3r = Eigen::Matrix<real_t, 3, 1>;
    using VectorXcr = Eigen::Matrix<complex_t, Eigen::Dynamic, 1>;
    using Vector3cr = Eigen::Matrix<complex_t, 3, 1>;

    using RowVectorXr = Eigen::Matrix<real_t, 1, Eigen::Dynamic>;
    using RowVector2r = Eigen::Matrix<real_t, 1, 2>;
    using RowVector3r = Eigen::Matrix<real_t, 1, 3>;

    using ArrayXb  = Eigen::Array<bool, Eigen::Dynamic, 1>;
    using ArrayXr  = Eigen::Array<real_t, Eigen::Dynamic, 1>;
    using ArrayXcr = Eigen::Array<complex_t, Eigen::Dynamic, 1>;

    using ArrayX3r = Eigen::Array<real_t, Eigen::Dynamic, 3>;
    using ArrayXXr  = Eigen::Array<real_t, Eigen::Dynamic, Eigen::Dynamic>;
    using ArrayXXcr = Eigen::Array<complex_t, Eigen::Dynamic, Eigen::Dynamic>;

    using MatrixXr = Eigen::Matrix<real_t, Eigen::Dynamic, Eigen::Dynamic>;
    using Matrix3r = Eigen::Matrix<real_t, 3, 3>;
    using Matrix2Xr = Eigen::Matrix<real_t, 2, Eigen::Dynamic>;
    using Matrix3Xr = Eigen::Matrix<real_t, 3, Eigen::Dynamic>;
    using Matrix4Xr = Eigen::Matrix<real_t, 4, Eigen::Dynamic>;
    using MatrixX2r = Eigen::Matrix<real_t, Eigen::Dynamic, 2>;
    using MatrixX3r = Eigen::Matrix<real_t, Eigen::Dynamic, 3>;
    using MatrixXcr = Eigen::Matrix<complex_t, Eigen::Dynamic, Eigen::Dynamic>;
    using MatrixX3cr = Eigen::Matrix<complex_t, Eigen::Dynamic, 3>;

    using TomlVariant = std::variant<std::monostate, bool, int64, double, std::string, vec1d>;
    using TomlPair = std::pair<std::string_view, TomlVariant>;

    // Defaults for optional keys, always built through one of these factories.
    // Writing the literal directly is a trap: `{"Key", "text"}` selects bool
    // (const char* -> bool is a standard conversion, const char* -> std::string is a
    // user-defined one), and `{"Key", 1}` is ambiguous between bool/int64/double.
    inline TomlVariant default_bool(const bool value) { return TomlVariant{value}; }
    inline TomlVariant default_int(const int64 value) { return TomlVariant{value}; }
    inline TomlVariant default_real(const double value) { return TomlVariant{value}; }
    inline TomlVariant default_str(std::string value) { return TomlVariant{value}; }

    consteval real_t operator""_r(const long double val) {
        return static_cast<real_t>(val);
    }

    consteval int64 operator""_i64(unsigned long long int val) {
        return static_cast<int64>(val);
    }

}

#endif // VENTUSGEN_CORE_ALIASES_H
