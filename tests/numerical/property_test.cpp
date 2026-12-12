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

#include <cmath>
#include <random>
#include <span>
#include <vector>

#include "genesis/physics/gravity/force.hpp"

using genesis::math::Vec3;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double COMPARE_ATOL = 1e-12;
constexpr double COMPARE_RTOL = 1e-9;

std::vector<Body> deterministic_state(unsigned bodies_count) {
    // Fixed seed recorded here; the generator is the standard 64 bit
    // Mersenne Twister from the C++ standard library.
    std::mt19937_64 generator{20261213u};
    std::uniform_real_distribution<double> mass_range{0.1, 10.0};
    std::uniform_real_distribution<double> position_range{-5.0, 5.0};
    std::uniform_real_distribution<double> velocity_range{-1.0, 1.0};
    std::vector<Body> bodies;
    bodies.reserve(bodies_count);
    for (unsigned index = 0; index < bodies_count; ++index) {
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

/// Rodrigues rotation of a vector about a unit axis by an angle.
[[nodiscard]] Vec3 rotate(Vec3 vector, Vec3 axis, double angle) {
    const double cosine = std::cos(angle);
    const double sine = std::sin(angle);
    return vector * cosine + genesis::math::cross(axis, vector) * sine +
           axis * (genesis::math::dot(axis, vector) * (1.0 - cosine));
}

GENESIS_TEST(properties, translation_invariance) {
    const std::vector<Body> bodies = deterministic_state(6);
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    const std::vector<Vec3> reference = evaluate(evaluator, bodies);
    for (const Vec3 shift : {Vec3{0.0, 0.0, 0.0}, Vec3{3.0, -7.5, 2.25}, Vec3{-1e3, 1e-3, 42.0}}) {
        std::vector<Body> shifted = bodies;
        for (Body& body : shifted) {
            body.position = body.position + shift;
        }
        const std::vector<Vec3> shifted_accelerations = evaluate(evaluator, shifted);
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            GENESIS_CHECK_NEAR(shifted_accelerations[index].x, reference[index].x, COMPARE_ATOL,
                               COMPARE_RTOL);
            GENESIS_CHECK_NEAR(shifted_accelerations[index].y, reference[index].y, COMPARE_ATOL,
                               COMPARE_RTOL);
            GENESIS_CHECK_NEAR(shifted_accelerations[index].z, reference[index].z, COMPARE_ATOL,
                               COMPARE_RTOL);
        }
    }
}

GENESIS_TEST(properties, rotation_covariance) {
    const std::vector<Body> bodies = deterministic_state(6);
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    const std::vector<Vec3> reference = evaluate(evaluator, bodies);
    const Vec3 axis{1.0 / std::sqrt(3.0), 1.0 / std::sqrt(3.0), 1.0 / std::sqrt(3.0)};
    for (const double angle :
         {0.5 * std::numbers::pi, std::numbers::pi, -0.25 * std::numbers::pi, 1.2345}) {
        std::vector<Body> rotated = bodies;
        for (Body& body : rotated) {
            body.position = rotate(body.position, axis, angle);
        }
        const std::vector<Vec3> rotated_accelerations = evaluate(evaluator, rotated);
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            const Vec3 expected = rotate(reference[index], axis, angle);
            GENESIS_CHECK_NEAR(rotated_accelerations[index].x, expected.x, COMPARE_ATOL,
                               COMPARE_RTOL);
            GENESIS_CHECK_NEAR(rotated_accelerations[index].y, expected.y, COMPARE_ATOL,
                               COMPARE_RTOL);
            GENESIS_CHECK_NEAR(rotated_accelerations[index].z, expected.z, COMPARE_ATOL,
                               COMPARE_RTOL);
        }
    }
}

GENESIS_TEST(properties, net_internal_force_is_zero) {
    for (unsigned count : {2u, 5u, 12u}) {
        const std::vector<Body> bodies = deterministic_state(count);
        DirectForceEvaluator evaluator{GravityParameters{2.5, 0.0}};
        const std::vector<Vec3> accelerations = evaluate(evaluator, bodies);
        Vec3 net{0.0, 0.0, 0.0};
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            net = net + accelerations[index] * bodies[index].mass;
        }
        GENESIS_CHECK_NEAR(net.x, 0.0, COMPARE_ATOL, 1e-9);
        GENESIS_CHECK_NEAR(net.y, 0.0, COMPARE_ATOL, 1e-9);
        GENESIS_CHECK_NEAR(net.z, 0.0, COMPARE_ATOL, 1e-9);
    }
}

GENESIS_TEST(properties, accelerations_are_finite_for_valid_states) {
    for (unsigned count : {2u, 8u, 33u}) {
        const std::vector<Body> bodies = deterministic_state(count);
        DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
        const std::vector<Vec3> accelerations = evaluate(evaluator, bodies);
        for (const Vec3 acceleration : accelerations) {
            GENESIS_CHECK(genesis::math::is_finite(acceleration));
        }
    }
}

} // namespace

GENESIS_TEST_MAIN()
