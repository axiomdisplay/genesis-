// GENESIS unit tests: force evaluation.
//
// Expected values are analytic computations of the documented equations,
// written out in the case comments. The two body configuration uses
// dyadically representable values so the arithmetic is exact; a tight
// tolerance guards accumulation nuance only.

#include "test_framework.hpp"

#include <cmath>
#include <ranges>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

using genesis::math::Vec3;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double TIGHT_ATOL = 1e-15;
constexpr double TIGHT_RTOL = 1e-15;

// Two bodies on the x axis with dyadic values:
//   G = 1.5, m_1 = 2, m_2 = 3, x_1 = 0, x_2 = 4, r = 4.
//   a_1 = G m_2 (x_2 - x_1) / r^3 = 1.5 * 3 * 4 / 64 = 0.28125.
//   a_2 = G m_1 (x_1 - x_2) / r^3 = 1.5 * 2 * (-4) / 64 = -0.1875.
//   m_1 a_1 + m_2 a_2 = 0.5625 - 0.5625 = 0 exactly.
constexpr double FIXTURE_G = 1.5;
constexpr double FIXTURE_MASS_FIRST = 2.0;
constexpr double FIXTURE_MASS_SECOND = 3.0;
constexpr double FIXTURE_SEPARATION = 4.0;
// Expected accelerations of the two body fixture, from the comment above.
constexpr double EXPECTED_ACCELERATION_FIRST = 0.28125;
constexpr double EXPECTED_ACCELERATION_SECOND = -0.1875;
// Distinct positions of the rotation covariance case: exact dyadic values
// whose quarter turn is again exact.
constexpr Vec3 ROTATION_POSITION_FIRST{1.0, 2.0, 3.0};
constexpr Vec3 ROTATION_POSITION_SECOND{4.0, -1.0, 0.5};
// The shared position of the coincident bodies case.
constexpr Vec3 COINCIDENT_POSITION{1.0, 2.0, 3.0};
// Softening length of the softened denominator case, where the softening
// and the separation are both one.
constexpr double SOFTENED_SOFTENING = 1.0;

std::vector<Body> two_body_system() {
    return std::vector<Body>{
        Body{FIXTURE_MASS_FIRST, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{FIXTURE_MASS_SECOND, Vec3{FIXTURE_SEPARATION, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
    };
}

GravityParameters exact_parameters() {
    return GravityParameters{FIXTURE_G, 0.0};
}

GENESIS_TEST(force, two_body_acceleration) {
    std::vector<Body> bodies = two_body_system();
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK_NEAR(accelerations.front().x, EXPECTED_ACCELERATION_FIRST, TIGHT_ATOL,
                       TIGHT_RTOL);
    GENESIS_CHECK_NEAR(accelerations.front().y, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(accelerations.front().z, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(accelerations.back().x, EXPECTED_ACCELERATION_SECOND, TIGHT_ATOL,
                       TIGHT_RTOL);
    GENESIS_CHECK_NEAR(accelerations.back().y, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(accelerations.back().z, 0.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(force, net_internal_force_is_zero) {
    // Equal and opposite pair forces: the total m a sums to zero.
    std::vector<Body> bodies = two_body_system();
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    const Vec3 net =
        accelerations.front() * bodies.front().mass + accelerations.back() * bodies.back().mass;
    GENESIS_CHECK_NEAR(net.x + net.y + net.z, 0.0, 1e-15, 0.0);
}

GENESIS_TEST(force, equal_and_opposite_pair_contribution) {
    // With two bodies the acceleration of each is a single pair term, so
    // m_1 a_1 = -m_2 a_2 for the pair; verified componentwise.
    std::vector<Body> bodies = two_body_system();
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    const Vec3 force_on_first = accelerations.front() * bodies.front().mass;
    const Vec3 force_on_second = accelerations.back() * bodies.back().mass;
    GENESIS_CHECK_NEAR(force_on_first.x, -force_on_second.x, 1e-15, 0.0);
    GENESIS_CHECK_NEAR(force_on_first.y, -force_on_second.y, 1e-15, 0.0);
    GENESIS_CHECK_NEAR(force_on_first.z, -force_on_second.z, 1e-15, 0.0);
}

GENESIS_TEST(force, translation_invariance) {
    // Internal forces do not change under a uniform position shift. The
    // shifted difference subtraction is not exact in binary floating point,
    // so the comparison uses a relative tolerance justified by the
    // magnitude of the values.
    std::vector<Body> bodies = two_body_system();
    const Vec3 shift{7.0, -3.0, 2.5};
    std::vector<Body> shifted = bodies;
    for (Body& body : shifted) {
        body.position = body.position + shift;
    }
    std::vector<Vec3> accelerations(bodies.size());
    std::vector<Vec3> shifted_accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK(evaluator.evaluate(shifted, shifted_accelerations).has_value());
    // The two lists hold one entry per body of the fixture, so every
    // zipped pair is well formed.
    for (const auto& [acceleration, shifted_acceleration] :
         std::views::zip(accelerations, shifted_accelerations)) {
        GENESIS_CHECK_NEAR(shifted_acceleration.x, acceleration.x, 1e-15, 1e-12);
        GENESIS_CHECK_NEAR(shifted_acceleration.y, acceleration.y, 1e-15, 1e-12);
        GENESIS_CHECK_NEAR(shifted_acceleration.z, acceleration.z, 1e-15, 1e-12);
    }
}

GENESIS_TEST(force, rotation_covariance) {
    // A quarter turn about z maps (x, y, z) to (-y, x, z); accelerations
    // rotate identically. The rotation matrix entries 0 and 1 are exact.
    std::vector<Body> bodies = two_body_system();
    bodies.front().position = ROTATION_POSITION_FIRST;
    bodies.back().position = ROTATION_POSITION_SECOND;
    std::vector<Body> rotated = bodies;
    for (Body& body : rotated) {
        body.position = Vec3{-body.position.y, body.position.x, body.position.z};
    }
    std::vector<Vec3> accelerations(bodies.size());
    std::vector<Vec3> rotated_accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK(evaluator.evaluate(rotated, rotated_accelerations).has_value());
    // The two lists hold one entry per body of the fixture, so every
    // zipped pair is well formed.
    for (const auto& [acceleration, rotated_acceleration] :
         std::views::zip(accelerations, rotated_accelerations)) {
        GENESIS_CHECK_NEAR(rotated_acceleration.x, -acceleration.y, 1e-15, 1e-12);
        GENESIS_CHECK_NEAR(rotated_acceleration.y, acceleration.x, 1e-15, 1e-12);
        GENESIS_CHECK_NEAR(rotated_acceleration.z, acceleration.z, 1e-15, 1e-12);
    }
}

GENESIS_TEST(force, coincident_bodies_are_rejected) {
    std::vector<Body> bodies{
        Body{1.0, COINCIDENT_POSITION, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, COINCIDENT_POSITION, Vec3{0.0, 0.0, 0.0}},
    };
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    const auto result = evaluator.evaluate(bodies, accelerations);
    GENESIS_CHECK(!result.has_value());
    GENESIS_CHECK(result.error().code == genesis::core::ErrorCode::COINCIDENT_BODIES);
}

GENESIS_TEST(force, softened_acceleration_at_nonzero_distance) {
    // Softened denominator: a_1 = G m_2 d / (r^2 + eps^2)^(3/2) with
    // G = 1, m_2 = 1, d = (1, 0, 0), eps = 1: r^2 + eps^2 = 2,
    // (2)^(3/2) = 2.8284271247461903, a_1.x = 1/2.8284271247461903.
    std::vector<Body> bodies{
        Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, Vec3{1.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
    };
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{GravityParameters{1.0, SOFTENED_SOFTENING}};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    const double expected = 1.0 / std::pow(2.0, 1.5);
    GENESIS_CHECK_NEAR(accelerations.front().x, expected, 1e-15, 1e-12);
    GENESIS_CHECK_NEAR(accelerations.back().x, -expected, 1e-15, 1e-12);
}

GENESIS_TEST(force, softened_model_accepts_coincident_bodies) {
    // With softening the force law is regular at zero separation and the
    // pairwise contribution is the zero vector.
    std::vector<Body> bodies{
        Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
    };
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.5}};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK_NEAR(accelerations.front().x, 0.0, 1e-15, 0.0);
    GENESIS_CHECK_NEAR(accelerations.front().y, 0.0, 1e-15, 0.0);
    GENESIS_CHECK_NEAR(accelerations.front().z, 0.0, 1e-15, 0.0);
}

GENESIS_TEST(force, evaluation_counters) {
    std::vector<Body> bodies = two_body_system();
    std::vector<Vec3> accelerations(bodies.size());
    DirectForceEvaluator evaluator{exact_parameters()};
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    GENESIS_CHECK(evaluator.evaluation_count() == 2);
    // Two ordered pairs per evaluation with two bodies: 2 * 2 = 4.
    GENESIS_CHECK(evaluator.pair_interaction_count() == 4);
    evaluator.reset_counters();
    GENESIS_CHECK(evaluator.evaluation_count() == 0);
    GENESIS_CHECK(evaluator.pair_interaction_count() == 0);
}

GENESIS_TEST(force, buffer_size_mismatch_is_rejected) {
    std::vector<Body> bodies = two_body_system();
    std::vector<Vec3> accelerations(3);
    DirectForceEvaluator evaluator{exact_parameters()};
    const auto result = evaluator.evaluate(bodies, accelerations);
    GENESIS_CHECK(!result.has_value());
    GENESIS_CHECK(result.error().code == genesis::core::ErrorCode::INVALID_INPUT);
}

} // namespace

GENESIS_TEST_MAIN()
