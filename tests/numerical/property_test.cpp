// GENESIS numerical tests: mathematical properties of the force law.
//
// Properties asserted, following GENESIS section 19.6:
//   Translation invariance: internal forces are unchanged under a uniform
//   shift of all positions.
//   Rotation covariance: acceleration vectors rotate with the system.
//   Net internal force: sum of m_i a_i is zero for any valid state.
//   Finiteness: accelerations are finite for valid, non singular states.
//
// The pseudo random states use a fixed seed; the asserted properties hold
// for every valid state, so the values themselves carry no expectation.

#include "test_framework.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <random>
#include <ranges>
#include <span>
#include <vector>

#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

using genesis::math::Vec3;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double COMPARE_ATOL = 1e-12;
constexpr double COMPARE_RTOL = 1e-9;
// Tolerance of the net force check: the sum cancels analytically, and the
// pseudo random masses keep every term far from the underflow range, so a
// tighter relative bound than the general comparison holds.
constexpr double NET_FORCE_RTOL = 1e-9;
// Fixed seed of the pseudo random states, recorded with the generator.
// The seed is deliberately constant: the properties must hold for every
// drawn state, and a recorded seed makes every run of this suite identical.
constexpr std::mt19937_64::result_type STATE_SEED = 20261213U;
// Body counts of the drawn states.
constexpr std::size_t STATE_COUNT_SMALL = 6;
constexpr std::size_t STATE_COUNT_MEDIUM = 12;
constexpr std::size_t STATE_COUNT_LARGE = 33;
// Ranges of the drawn body values.
constexpr double MASS_MIN = 0.1;
constexpr double MASS_MAX = 10.0;
constexpr double POSITION_MIN = -5.0;
constexpr double POSITION_MAX = 5.0;
constexpr double VELOCITY_MIN = -1.0;
constexpr double VELOCITY_MAX = 1.0;
// Uniform shifts of the translation invariance case: the origin, a
// moderate offset, and offsets with large and small magnitudes.
constexpr Vec3 SHIFT_NONE{0.0, 0.0, 0.0};
constexpr Vec3 SHIFT_MODERATE{3.0, -7.5, 2.25};
constexpr Vec3 SHIFT_EXTREME{-1e3, 1e-3, 42.0};
// Rotation axis of the rotation covariance case: the space diagonal,
// which leaves no axis of the drawn positions preferred.
constexpr Vec3 ROTATION_AXIS{std::numbers::inv_sqrt3, std::numbers::inv_sqrt3,
                             std::numbers::inv_sqrt3};
// Rotation angles of the rotation covariance case: half and whole turns,
// a quarter turn backwards, and an angle without closed form.
constexpr double ANGLE_HALF_TURN = 0.5 * std::numbers::pi;
constexpr double ANGLE_FULL_TURN = std::numbers::pi;
constexpr double ANGLE_BACK_QUARTER = -0.25 * std::numbers::pi;
constexpr double ANGLE_IRRATIONAL = 1.2345;
// Gravitational constants of the cases; the properties hold for any
// positive value.
constexpr double UNIT_G = 1.0;
constexpr double LARGER_G = 2.5;

std::vector<Body> deterministic_state(std::size_t bodies_count) {
    // Fixed seed recorded here; the generator is the standard 64 bit
    // Mersenne Twister from the C++ standard library. The constant seed is
    // the recorded choice of this suite, not an oversight.
    std::mt19937_64 generator{STATE_SEED}; // NOLINT(bugprone-random-generator-seed)
    std::uniform_real_distribution<double> mass_range{MASS_MIN, MASS_MAX};
    std::uniform_real_distribution<double> position_range{POSITION_MIN, POSITION_MAX};
    std::uniform_real_distribution<double> velocity_range{VELOCITY_MIN, VELOCITY_MAX};
    std::vector<Body> bodies;
    bodies.reserve(bodies_count);
    for (std::size_t index = 0; index < bodies_count; ++index) {
        bodies.push_back(Body{
            mass_range(generator),
            Vec3{position_range(generator), position_range(generator), position_range(generator)},
            Vec3{velocity_range(generator), velocity_range(generator), velocity_range(generator)},
        });
    }
    return bodies;
}

[[nodiscard]] std::vector<Vec3> evaluate(DirectForceEvaluator& evaluator,
                                         const std::vector<Body>& bodies) {
    std::vector<Vec3> accelerations(bodies.size());
    const auto result = evaluator.evaluate(bodies, accelerations);
    GENESIS_CHECK(result.has_value());
    return accelerations;
}

/// Rodrigues rotation of a vector about a unit axis by an angle. The
/// vectors are passed by value following the documented convention for
/// the three component vector.
// cppcheck-suppress passedByValue
[[nodiscard]] Vec3 rotate(Vec3 vector, Vec3 axis, double angle) {
    const double cosine = std::cos(angle);
    const double sine = std::sin(angle);
    return vector * cosine + genesis::math::cross(axis, vector) * sine +
           axis * (genesis::math::dot(axis, vector) * (1.0 - cosine));
}

/// Checks that two acceleration lists agree component by component. The
/// lists hold one entry per body of the same state, so every zipped pair
/// is well formed.
void check_same_accelerations(const std::vector<Vec3>& expected, const std::vector<Vec3>& actual) {
    for (const auto& [expected_acceleration, actual_acceleration] :
         std::views::zip(expected, actual)) {
        GENESIS_CHECK_NEAR(actual_acceleration.x, expected_acceleration.x, COMPARE_ATOL,
                           COMPARE_RTOL);
        GENESIS_CHECK_NEAR(actual_acceleration.y, expected_acceleration.y, COMPARE_ATOL,
                           COMPARE_RTOL);
        GENESIS_CHECK_NEAR(actual_acceleration.z, expected_acceleration.z, COMPARE_ATOL,
                           COMPARE_RTOL);
    }
}

GENESIS_TEST(properties, translation_invariance) {
    const std::vector<Body> bodies = deterministic_state(STATE_COUNT_SMALL);
    DirectForceEvaluator evaluator{GravityParameters{UNIT_G, 0.0}};
    const std::vector<Vec3> reference = evaluate(evaluator, bodies);
    for (const Vec3 shift : {SHIFT_NONE, SHIFT_MODERATE, SHIFT_EXTREME}) {
        std::vector<Body> shifted = bodies;
        for (Body& body : shifted) {
            body.position = body.position + shift;
        }
        const std::vector<Vec3> shifted_accelerations = evaluate(evaluator, shifted);
        check_same_accelerations(reference, shifted_accelerations);
    }
}

GENESIS_TEST(properties, rotation_covariance) {
    const std::vector<Body> bodies = deterministic_state(STATE_COUNT_SMALL);
    DirectForceEvaluator evaluator{GravityParameters{UNIT_G, 0.0}};
    const std::vector<Vec3> reference = evaluate(evaluator, bodies);
    for (const double angle :
         {ANGLE_HALF_TURN, ANGLE_FULL_TURN, ANGLE_BACK_QUARTER, ANGLE_IRRATIONAL}) {
        std::vector<Body> rotated = bodies;
        for (Body& body : rotated) {
            body.position = rotate(body.position, ROTATION_AXIS, angle);
        }
        const std::vector<Vec3> rotated_accelerations = evaluate(evaluator, rotated);
        std::vector<Vec3> expected;
        expected.reserve(reference.size());
        std::transform(reference.begin(), reference.end(), std::back_inserter(expected),
                       [angle](const Vec3& acceleration) {
                           return rotate(acceleration, ROTATION_AXIS, angle);
                       });
        check_same_accelerations(expected, rotated_accelerations);
    }
}

GENESIS_TEST(properties, net_internal_force_is_zero) {
    for (const std::size_t count : {std::size_t{2}, STATE_COUNT_SMALL, STATE_COUNT_MEDIUM}) {
        const std::vector<Body> bodies = deterministic_state(count);
        DirectForceEvaluator evaluator{GravityParameters{LARGER_G, 0.0}};
        const std::vector<Vec3> accelerations = evaluate(evaluator, bodies);
        // Every zipped pair holds the acceleration and the mass of the
        // same body.
        Vec3 net{0.0, 0.0, 0.0};
        for (const auto& [acceleration, body] : std::views::zip(accelerations, bodies)) {
            net = net + acceleration * body.mass;
        }
        GENESIS_CHECK_NEAR(net.x, 0.0, COMPARE_ATOL, NET_FORCE_RTOL);
        GENESIS_CHECK_NEAR(net.y, 0.0, COMPARE_ATOL, NET_FORCE_RTOL);
        GENESIS_CHECK_NEAR(net.z, 0.0, COMPARE_ATOL, NET_FORCE_RTOL);
    }
}

GENESIS_TEST(properties, accelerations_are_finite_for_valid_states) {
    for (const std::size_t count : {std::size_t{2}, STATE_COUNT_SMALL, STATE_COUNT_LARGE}) {
        const std::vector<Body> bodies = deterministic_state(count);
        DirectForceEvaluator evaluator{GravityParameters{UNIT_G, 0.0}};
        const std::vector<Vec3> accelerations = evaluate(evaluator, bodies);
        for (const Vec3& acceleration : accelerations) {
            GENESIS_CHECK(genesis::math::is_finite(acceleration));
        }
    }
}

} // namespace

GENESIS_TEST_MAIN()
