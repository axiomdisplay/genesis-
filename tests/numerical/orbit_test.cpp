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
#include <vector>

#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/physics/gravity/force.hpp"

using genesis::math::Vec3;
using genesis::numerical::IntegratorKind;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double TIGHT_ATOL = 1e-15;

std::vector<Body> circular_pair() {
    return std::vector<Body>{
        Body{0.5, Vec3{0.5, 0.0, 0.0}, Vec3{0.0, 0.5, 0.0}},
        Body{0.5, Vec3{-0.5, 0.0, 0.0}, Vec3{0.0, -0.5, 0.0}},
    };
}

/// Advances the bodies n steps with the selected method.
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

/// Total energy of a body set under G = 1 without softening.
double total_energy(const std::vector<Body>& bodies) {
    double kinetic = 0.0;
    for (const Body& body : bodies) {
        kinetic += 0.5 * body.mass * genesis::math::squared_norm(body.velocity);
    }
    double potential = 0.0;
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            potential -= bodies[i].mass * bodies[j].mass /
                         genesis::math::norm(bodies[j].position - bodies[i].position);
        }
    }
    return kinetic + potential;
}

GENESIS_TEST(orbit, circular_orbit_closes_after_one_period) {
    std::vector<Body> bodies = circular_pair();
    constexpr std::uint64_t STEPS = 1000;
    const double time_step = 2.0 * std::numbers::pi / static_cast<double>(STEPS);
    GENESIS_CHECK(advance(bodies, IntegratorKind::VELOCITY_VERLET, time_step, STEPS));
    // Analytic position of body one at t = 2 pi is the initial position.
    const double error = genesis::math::norm(bodies[0].position - Vec3{0.5, 0.0, 0.0});
    // Second order method with h = 6.28e-3: h^2 = 3.9e-5, bound 1e-4 carries
    // a wide margin.
    GENESIS_CHECK(error < 1e-4);
}

GENESIS_TEST(orbit, kepler_periapsis_returns_after_one_period) {
    // Relative state at periapsis: d = (0.5, 0, 0), d_dot = (0, sqrt(3), 0).
    // Bodies are placed symmetrically about the center of mass.
    const Vec3 relative_position{0.5, 0.0, 0.0};
    const Vec3 relative_velocity{0.0, std::sqrt(3.0), 0.0};
    std::vector<Body> bodies{
        Body{0.5, relative_position * -0.5, relative_velocity * -0.5},
        Body{0.5, relative_position * 0.5, relative_velocity * 0.5},
    };
    const std::vector<Body> initial = bodies;
    constexpr std::uint64_t STEPS = 2000;
    const double period = 2.0 * std::numbers::pi;
    const double time_step = period / static_cast<double>(STEPS);
    GENESIS_CHECK(advance(bodies, IntegratorKind::VELOCITY_VERLET, time_step, STEPS));
    const double error = genesis::math::norm(bodies[0].position - initial[0].position);
    // h = 3.1e-3, h^2 = 9.9e-6 with an eccentricity dependent constant; the
    // bound 1e-3 carries a wide margin.
    GENESIS_CHECK(error < 1e-3);
    // Energy is conserved to the same order.
    const double initial_energy = total_energy(initial);
    const double final_energy = total_energy(bodies);
    GENESIS_CHECK_NEAR(final_energy, initial_energy, 1e-6 * std::abs(initial_energy), 0.0);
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
    const double error = genesis::math::norm(bodies[0].position - initial[0].position);
    GENESIS_CHECK(error < 1e-3);
}

GENESIS_TEST(orbit, verlet_energy_stays_bounded_over_long_run) {
    // Twenty periods at h = 0.02: the bounded oscillation of a symplectic
    // method stays within h^2 scale, asserted as 1e-3 relative.
    std::vector<Body> bodies = circular_pair();
    const double initial_energy = total_energy(bodies);
    constexpr std::uint64_t STEPS = 6284; // 20 * 2 pi / 0.02, rounded up.
    constexpr double TIME_STEP = 0.02;
    GENESIS_CHECK(advance(bodies, IntegratorKind::VELOCITY_VERLET, TIME_STEP, STEPS));
    const double final_energy = total_energy(bodies);
    GENESIS_CHECK_NEAR(final_energy, initial_energy, 1e-3 * std::abs(initial_energy), 0.0);
}

GENESIS_TEST(orbit, explicit_euler_energy_drifts) {
    // The same run with explicit Euler accumulates energy; this documents
    // why it is not a default orbital integrator (GENESIS section 10.2).
    std::vector<Body> bodies = circular_pair();
    const double initial_energy = total_energy(bodies);
    constexpr std::uint64_t STEPS = 6284;
    constexpr double TIME_STEP = 0.02;
    GENESIS_CHECK(advance(bodies, IntegratorKind::EXPLICIT_EULER, TIME_STEP, STEPS));
    const double final_energy = total_energy(bodies);
    const double relative_change =
        std::abs(final_energy - initial_energy) / std::abs(initial_energy);
    // First order drift over twenty periods exceeds ten percent.
    GENESIS_CHECK(relative_change > 0.1);
}

} // namespace

GENESIS_TEST_MAIN()
