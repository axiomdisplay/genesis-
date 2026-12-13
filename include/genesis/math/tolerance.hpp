// GENESIS math: tolerance policy helpers.
//
// GENESIS section 7.4 distinguishes six tolerance categories. This header
// implements the three comparison categories that have a subject in the
// current version:
//
//   - absolute tolerance, through the atol member below,
//   - relative tolerance, through the rtol member below,
//   - scale aware comparison, through the documented comparison
//     |value - reference| <= atol + rtol * |reference|,
//     in which reference is the trusted value.
//
// The three remaining categories of that section have no subject in this
// version and are therefore not implemented here: physical measurement
// uncertainty (no measurement data is recorded), solver error tolerance
// (every integrator of this version reports has_local_error_estimate as
// false), and regression test tolerance (no regression fixtures exist;
// docs/developer-guide/testing.md records the gap). Vector comparison
// uses the Euclidean norm of the difference. This is a comparison policy,
// not a universal accuracy criterion; every call site must justify its
// tolerance values.

#ifndef GENESIS_MATH_TOLERANCE_HPP
#define GENESIS_MATH_TOLERANCE_HPP

#include <cmath>
#include <limits>

#include "genesis/math/vec3.hpp"

namespace genesis::math {

/// A pair of absolute and relative tolerances. Both values must be finite
/// and non negative.
struct Tolerance {
    double atol;
    double rtol;
};

/// True when value agrees with reference within the documented comparison
/// policy.
[[nodiscard]] inline bool nearly_equal(double value, double reference, Tolerance tol) noexcept {
    const double difference = std::abs(value - reference);
    return difference <= tol.atol + (tol.rtol * std::abs(reference));
}

/// True when the Euclidean distance between value and reference satisfies
/// the documented comparison policy applied to the vector as a whole.
[[nodiscard]] inline bool nearly_equal(math::Vec3 value, math::Vec3 reference,
                                       Tolerance tol) noexcept {
    return norm(value - reference) <= tol.atol + (tol.rtol * norm(reference));
}

/// Relative error |value - reference| / |reference|. Returns positive
/// infinity when the reference is zero and the value is nonzero, and zero
/// when both are zero.
[[nodiscard]] inline double relative_error(double value, double reference) noexcept {
    const double difference = std::abs(value - reference);
    if (reference == 0.0) {
        return difference == 0.0 ? 0.0 : std::numeric_limits<double>::infinity();
    }
    return difference / std::abs(reference);
}

} // namespace genesis::math

#endif // GENESIS_MATH_TOLERANCE_HPP
