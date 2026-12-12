// GENESIS numerical tests: convergence order and time reversal.
//
// Observed order follows GENESIS section 11.2:
//   p_obs = log(E(h1) / E(h2)) / log(h1 / h2)
// The error is the position error of body one at the fixed time t = 1.0
// against the analytic circular solution, measured for step sizes
// h = 1 / n. A fixed evaluation time away from a full orbit period avoids
// the partial cancellation of the leading error term that some methods
// show at period end, so the measured order reflects the method itself.
// Velocity Verlet must show second order and the Euler methods first
// order.
//
// The time reversal case flips velocities after a forward run and
// integrates back; a self adjoint method returns to the initial state.

#include "test_framework.hpp"

#include <cmath>
#include <vector>

#include "genesis/math/tolerance.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/force.hpp"

using genesis::math::Vec3;
using genesis::numerical::IntegratorKind;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

/// The evaluation time of the convergence measurements. It is not a
/// multiple of the orbit period.
constexpr double EVALUATION_TIME = 1.0;

std::vector<Body> circular_pair() {
    return std::vector<Body>{
        Body{0.5, Vec3{0.5, 0.0, 0.0}, Vec3{0.0, 0.5, 0.0}},
        Body{0.5, Vec3{-0.5, 0.0, 0.0}, Vec3{0.0, -0.5, 0.0}},
    };
}

/// Integrates to the fixed evaluation time and returns the position error
/// of body one against the analytic solution x1(t) = 0.5 (cos t, sin t, 0).
double position_error_at_fixed_time(IntegratorKind kind, std::uint64_t steps) {
    std::vector<Body> bodies = circular_pair();
    const double time_step = EVALUATION_TIME / static_cast<double>(steps);
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator = genesis::numerical::make_integrator(kind, time_step);
    if (!integrator.has_value()) {
        return 1.0;
    }
    for (std::uint64_t step = 0; step < steps; ++step) {
        if (!genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value()) {
            return 1.0;
        }
    }
    const Vec3 reference{0.5 * std::cos(EVALUATION_TIME), 0.5 * std::sin(EVALUATION_TIME), 0.0};
    return genesis::math::norm(bodies[0].position - reference);
}

/// Observed order from two errors at step ratio 2.
double observed_order(double coarse_error, double fine_error) {
    return std::log(coarse_error / fine_error) / std::log(2.0);
}

/// Checks the observed order of one method within a window around the
/// expected order. The window of plus or minus 0.15 accounts for the
/// preasymptotic contribution at the coarsest step size.
void check_order(IntegratorKind kind, double expected_order) {
    const double coarse = position_error_at_fixed_time(kind, 500);
    const double middle = position_error_at_fixed_time(kind, 1000);
    const double fine = position_error_at_fixed_time(kind, 2000);
    GENESIS_CHECK(coarse > middle);
    GENESIS_CHECK(middle > fine);
    const double first_order = observed_order(coarse, middle);
    const double second_order = observed_order(middle, fine);
    GENESIS_CHECK(first_order > expected_order - 0.15);
    GENESIS_CHECK(first_order < expected_order + 0.15);
    GENESIS_CHECK(second_order > expected_order - 0.15);
    GENESIS_CHECK(second_order < expected_order + 0.15);
}

GENESIS_TEST(convergence, velocity_verlet_is_second_order) {
    check_order(IntegratorKind::VELOCITY_VERLET, 2.0);
}

GENESIS_TEST(convergence, explicit_euler_is_first_order) {
    check_order(IntegratorKind::EXPLICIT_EULER, 1.0);
}

GENESIS_TEST(convergence, semi_implicit_euler_is_first_order) {
    check_order(IntegratorKind::SEMI_IMPLICIT_EULER, 1.0);
}

GENESIS_TEST(convergence, velocity_verlet_is_time_reversible) {
    // Forward 1000 steps, velocity flip, 1000 steps back, flip back.
    std::vector<Body> bodies = circular_pair();
    const std::vector<Body> initial = bodies;
    const double time_step = 0.005;
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator =
        genesis::numerical::make_integrator(IntegratorKind::VELOCITY_VERLET, time_step);
    GENESIS_CHECK(integrator.has_value());
    for (std::uint64_t step = 0; step < 1000; ++step) {
        GENESIS_CHECK(
            genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value());
    }
    for (Body& body : bodies) {
        body.velocity = -body.velocity;
    }
    for (std::uint64_t step = 0; step < 1000; ++step) {
        GENESIS_CHECK(
            genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value());
    }
    for (Body& body : bodies) {
        body.velocity = -body.velocity;
    }
    // Roundoff over two thousand steps keeps the return within 1e-10.
    const genesis::math::Tolerance reversal_tolerance{1e-10, 1e-10};
    GENESIS_CHECK(
        genesis::math::nearly_equal(bodies[0].position, initial[0].position, reversal_tolerance));
    GENESIS_CHECK(
        genesis::math::nearly_equal(bodies[1].position, initial[1].position, reversal_tolerance));
    GENESIS_CHECK(
        genesis::math::nearly_equal(bodies[0].velocity, initial[0].velocity, reversal_tolerance));
}

GENESIS_TEST(convergence, explicit_euler_is_not_time_reversible) {
    // The same procedure with explicit Euler does not return, which
    // documents the method property distinction.
    std::vector<Body> bodies = circular_pair();
    const std::vector<Body> initial = bodies;
    const double time_step = 0.005;
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator =
        genesis::numerical::make_integrator(IntegratorKind::EXPLICIT_EULER, time_step);
    GENESIS_CHECK(integrator.has_value());
    for (std::uint64_t step = 0; step < 1000; ++step) {
        GENESIS_CHECK(
            genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value());
    }
    for (Body& body : bodies) {
        body.velocity = -body.velocity;
    }
    for (std::uint64_t step = 0; step < 1000; ++step) {
        GENESIS_CHECK(
            genesis::numerical::step_integrator(*integrator, bodies, evaluator).has_value());
    }
    for (Body& body : bodies) {
        body.velocity = -body.velocity;
    }
    const double error = genesis::math::norm(bodies[0].position - initial[0].position);
    GENESIS_CHECK(error > 1e-6);
}

GENESIS_TEST(convergence, invalid_step_sizes_are_rejected) {
    for (const double invalid : {0.0, -0.5, std::nan("")}) {
        const auto integrator =
            genesis::numerical::make_integrator(IntegratorKind::VELOCITY_VERLET, invalid);
        GENESIS_CHECK(!integrator.has_value());
        GENESIS_CHECK(integrator.error().code == genesis::core::ErrorCode::INVALID_INPUT);
    }
}

} // namespace

GENESIS_TEST_MAIN()
