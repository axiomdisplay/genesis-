// GENESIS numerical tests: reference orbits.
//
// Test problems and their analytic references:
//
// Circular orbit: two equal masses of one half at distance one with G = 1.
// The relative orbit is a uniform rotation with angular frequency
// omega = sqrt(G (m1 + m2) / r^3) = 1 and period 2 pi. Body one follows
// x1(t) = 0.5 (cos t, sin t, 0).
//
// Kepler orbit: relative semi major axis one, eccentricity one half,
// gravitational parameter one. The period is P = 2 pi; started at periapsis
// with relative speed sqrt(3), the state returns to the periapsis after one
// period.
//
// Softened orbit: distance one, softening one half, gravitational parameter
// one. The relative circular frequency is omega = r / (r^2 + eps^2)^(3/2)
// and the orbit closes with period 2 pi / omega.
//
// Tolerances: the integration error of a second order method over these
// runs is of order h^2 with a moderate constant; the asserted bounds carry
// a wide margin over that estimate, and the convergence test in
// convergence_test.cpp verifies the order itself.

#include "test_framework.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <numeric>
#include <vector>

#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

using genesis::math::Vec3;
using genesis::numerical::IntegratorKind;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double TIGHT_ATOL = 1e-15;
// Position error bound of the circular orbit case: a second order method
// with h = 6.28e-3 has h^2 = 3.9e-5, and the bound carries a wide margin
// over that estimate.
constexpr double CIRCULAR_POSITION_BOUND = 1e-4;
// Position error bounds of the Kepler and the softened orbit cases:
// h = 3.1e-3 with h^2 = 9.9e-6 and an eccentricity dependent constant;
// the bounds carry a wide margin.
constexpr double KEPLER_POSITION_BOUND = 1e-3;
// Relative energy conservation bound of the Kepler case.
constexpr double KEPLER_ENERGY_RTOL = 1e-6;
// Relative energy bound of the bounded symplectic oscillation over twenty
// periods at h = 0.02: h^2 scale with a wide margin.
constexpr double LONG_RUN_ENERGY_RTOL = 1e-3;
// Step count and size of the long run: twenty periods at h = 0.02.
constexpr std::uint64_t LONG_RUN_STEPS = 6284; // 20 * 2 pi / 0.02, rounded up.
constexpr double LONG_RUN_TIME_STEP = 0.02;
// Relative energy drift that explicit Euler must exceed over the long
// run: first order drift over twenty periods exceeds ten percent.
constexpr double EULER_DRIFT_FLOOR = 0.1;

std::vector<Body> circular_pair() {
    return std::vector<Body>{
        Body{0.5, Vec3{0.5, 0.0, 0.0}, Vec3{0.0, 0.5, 0.0}},
        Body{0.5, Vec3{-0.5, 0.0, 0.0}, Vec3{0.0, -0.5, 0.0}},
    };
}

/// Advances the bodies n steps with the selected method. The step size
/// precedes the step count, matching the order of every call site and of
/// the documented integrator configuration.
// The bodies advance in place through the integrator steps, so the
// reference cannot be const; the analysis models a single call path.
// cppcheck-suppress constParameterReference
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
bool advance(std::vector<Body>& bodies, IntegratorKind kind, double time_step,
             std::uint64_t steps) {
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator = genesis::numerical::make_integrator(kind, time_step);
    if (!integrator.has_value()) {
        return false;
    }
    for (std::uint64_t step = 0; step < steps; ++step) {
        const auto result = genesis::numerical::step_integrator(*integrator, bodies, evaluator);
        if (!result.has_value()) {
            return false;
        }
    }
    return true;
}
// NOLINTEND(bugprone-easily-swappable-parameters)

/// Total energy of a body set under G = 1 without softening.
double total_energy(const std::vector<Body>& bodies) {
    const double kinetic =
        std::accumulate(bodies.begin(), bodies.end(), 0.0, [](double sum, const Body& body) {
            return sum + 0.5 * body.mass * genesis::math::squared_norm(body.velocity);
        });
    double potential = 0.0;
    // Both loop conditions bound their indices, which name the two bodies
    // of every unordered pair; the pairwise traversal mirrors the fused
    // pair pass of the diagnostics evaluator, so it stays a loop.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    // cppcheck-suppress useStlAlgorithm
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            // cppcheck-suppress useStlAlgorithm
            potential -= bodies[i].mass * bodies[j].mass /
                         genesis::math::norm(bodies[j].position - bodies[i].position);
        }
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return kinetic + potential;
}

GENESIS_TEST(orbit, circular_orbit_closes_after_one_period) {
    std::vector<Body> bodies = circular_pair();
    constexpr std::uint64_t STEPS = 1000;
    const double time_step = 2.0 * std::numbers::pi / static_cast<double>(STEPS);
    GENESIS_CHECK(advance(bodies, IntegratorKind::VELOCITY_VERLET, time_step, STEPS));
    // Analytic position of body one at t = 2 pi is the initial position;
    // the pair holds two bodies, so front names it.
    const double error = genesis::math::norm(bodies.front().position - Vec3{0.5, 0.0, 0.0});
    GENESIS_CHECK(error < CIRCULAR_POSITION_BOUND);
}

GENESIS_TEST(orbit, kepler_periapsis_returns_after_one_period) {
    // Relative state at periapsis: d = (0.5, 0, 0), d_dot = (0, sqrt(3), 0).
    // Bodies are placed symmetrically about the center of mass.
    const Vec3 relative_position{0.5, 0.0, 0.0};
    const Vec3 relative_velocity{0.0, std::numbers::sqrt3, 0.0};
    std::vector<Body> bodies{
        Body{0.5, relative_position * -0.5, relative_velocity * -0.5},
        Body{0.5, relative_position * 0.5, relative_velocity * 0.5},
    };
    const std::vector<Body> initial = bodies;
    constexpr std::uint64_t STEPS = 2000;
    const double period = 2.0 * std::numbers::pi;
    const double time_step = period / static_cast<double>(STEPS);
    GENESIS_CHECK(advance(bodies, IntegratorKind::VELOCITY_VERLET, time_step, STEPS));
    const double error = genesis::math::norm(bodies.front().position - initial.front().position);
    GENESIS_CHECK(error < KEPLER_POSITION_BOUND);
    // Energy is conserved to the same order.
    const double initial_energy = total_energy(initial);
    const double final_energy = total_energy(bodies);
    GENESIS_CHECK_NEAR(final_energy, initial_energy, KEPLER_ENERGY_RTOL * std::abs(initial_energy),
                       0.0);
}

GENESIS_TEST(orbit, softened_circular_orbit_closes) {
    // Circular relative motion under the softened force law: the relative
    // acceleration is d_dot_dot = -G(m1+m2) d / (r^2 + eps^2)^(3/2), so the
    // angular frequency satisfies omega^2 = G(m1+m2) / (r^2 + eps^2)^(3/2)
    // with r = 1, eps = 0.5, G(m1+m2) = 1: omega = 1.25^(-3/4).
    const double omega = std::pow(1.25, -0.75);
    const double period = 2.0 * std::numbers::pi / omega;
    constexpr std::uint64_t STEPS = 2000;
    const double time_step = period / static_cast<double>(STEPS);
    const Vec3 relative_position{1.0, 0.0, 0.0};
    const Vec3 relative_velocity{0.0, omega, 0.0};
    std::vector<Body> bodies{
        Body{0.5, relative_position * -0.5, relative_velocity * -0.5},
        Body{0.5, relative_position * 0.5, relative_velocity * 0.5},
    };
    const std::vector<Body> initial = bodies;
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.5}};
    auto integrator =
        genesis::numerical::make_integrator(IntegratorKind::VELOCITY_VERLET, time_step);
    GENESIS_CHECK(integrator.has_value());
    for (std::uint64_t step = 0; step < STEPS; ++step) {
        GENESIS_CHECK(
            genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value());
    }
    const double error = genesis::math::norm(bodies.front().position - initial.front().position);
    GENESIS_CHECK(error < KEPLER_POSITION_BOUND);
}

GENESIS_TEST(orbit, verlet_energy_stays_bounded_over_long_run) {
    // Twenty periods at h = 0.02: the bounded oscillation of a symplectic
    // method stays within h^2 scale, asserted relative to the initial
    // energy.
    std::vector<Body> bodies = circular_pair();
    const double initial_energy = total_energy(bodies);
    GENESIS_CHECK(
        advance(bodies, IntegratorKind::VELOCITY_VERLET, LONG_RUN_TIME_STEP, LONG_RUN_STEPS));
    const double final_energy = total_energy(bodies);
    GENESIS_CHECK_NEAR(final_energy, initial_energy,
                       LONG_RUN_ENERGY_RTOL * std::abs(initial_energy), 0.0);
}

GENESIS_TEST(orbit, explicit_euler_energy_drifts) {
    // The same run with explicit Euler accumulates energy; this documents
    // why it is not a default orbital integrator (GENESIS section 10.2).
    std::vector<Body> bodies = circular_pair();
    const double initial_energy = total_energy(bodies);
    GENESIS_CHECK(
        advance(bodies, IntegratorKind::EXPLICIT_EULER, LONG_RUN_TIME_STEP, LONG_RUN_STEPS));
    const double final_energy = total_energy(bodies);
    const double relative_change =
        std::abs(final_energy - initial_energy) / std::abs(initial_energy);
    GENESIS_CHECK(relative_change > EULER_DRIFT_FLOOR);
}

} // namespace

GENESIS_TEST_MAIN()
