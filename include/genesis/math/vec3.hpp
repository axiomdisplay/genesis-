// GENESIS math: three dimensional vectors for mechanical state.
//
// This type adds project specific semantics over a bare array of three
// doubles: finite value validation, tolerance based comparison through
// genesis::math::tolerance.hpp, and a stable public interface, as permitted
// by GENESIS section 7.2. It carries no unit information; units are
// declared by experiment configuration and carried in metadata.
//
// Ownership: a Vec3 is a value type with value semantics. All operations
// are noexcept and perform no allocation.

#ifndef GENESIS_MATH_VEC3_HPP
#define GENESIS_MATH_VEC3_HPP

#include <cmath>

namespace genesis::math {

/// Three component vector of doubles.
struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    /// Exact componentwise equality. Numerical comparison with tolerances is
    /// provided by nearly_equal in tolerance.hpp.
    friend constexpr bool operator==(Vec3 a, Vec3 b) noexcept = default;
};

[[nodiscard]] constexpr Vec3 operator+(Vec3 a, Vec3 b) noexcept {
    return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

[[nodiscard]] constexpr Vec3 operator-(Vec3 a, Vec3 b) noexcept {
    return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

[[nodiscard]] constexpr Vec3 operator-(Vec3 a) noexcept {
    return Vec3{-a.x, -a.y, -a.z};
}

[[nodiscard]] constexpr Vec3 operator*(Vec3 a, double s) noexcept {
    return Vec3{a.x * s, a.y * s, a.z * s};
}

[[nodiscard]] constexpr Vec3 operator*(double s, Vec3 a) noexcept {
    return a * s;
}

[[nodiscard]] constexpr Vec3 operator/(Vec3 a, double s) noexcept {
    return Vec3{a.x / s, a.y / s, a.z / s};
}

/// Euclidean inner product.
[[nodiscard]] constexpr double dot(Vec3 a, Vec3 b) noexcept {
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

/// Right handed cross product a x b.
[[nodiscard]] constexpr Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return Vec3{(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x)};
}

/// Squared Euclidean norm.
[[nodiscard]] constexpr double squared_norm(Vec3 a) noexcept {
    return dot(a, a);
}

/// Euclidean norm. Returns zero for the zero vector.
[[nodiscard]] inline double norm(Vec3 a) noexcept {
    return std::sqrt(squared_norm(a));
}

/// True when all components are finite, as defined by std::isfinite.
[[nodiscard]] constexpr bool is_finite(Vec3 a) noexcept {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}

} // namespace genesis::math

#endif // GENESIS_MATH_VEC3_HPP
