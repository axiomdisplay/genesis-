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
#include <cstdint>
#include <numbers>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/math/tolerance.hpp"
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

/// The evaluation time of the convergence measurements. It is not a
/// multiple of the orbit period.
constexpr double EVALUATION_TIME = 1.0;
/// Step counts of the three convergence measurements; every consecutive
/// pair holds the step ratio two from which the observed order follows.
constexpr std::uint64_t COARSE_STEPS = 500;
constexpr std::uint64_t MIDDLE_STEPS = 1000;
constexpr std::uint64_t FINE_STEPS = 2000;
/// Window around the expected order, accounting for the preasymptotic
/// contribution at the coarsest step size.
constexpr double ORDER_WINDOW = 0.15;
/// Step size and count of the time reversal runs: five time units each
/// way, short enough that the roundoff of the return stays small.
constexpr double REVERSAL_TIME_STEP = 0.005;
constexpr std::uint64_t REVERSAL_STEPS = 1000;
/// Roundoff bound of the self adjoint return over two thousand steps.
constexpr double REVERSAL_ATOL = 1e-10;
constexpr double REVERSAL_RTOL = 1e-10;
/// Position error floor that non reversible Euler must exceed on the
/// return trip.
constexpr double EULER_REVERSAL_ERROR_FLOOR = 1e-6;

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
    return genesis::math::norm(bodies.front().position - reference);
}

/// Observed order from two errors at step ratio 2.
double observed_order(double coarse_error, double fine_error) {
    return std::log(coarse_error / fine_error) / std::numbers::ln2;
}

/// Checks the observed order of one method within a window around the
/// expected order.
void check_order(IntegratorKind kind, double expected_order) {
    const double coarse = position_error_at_fixed_time(kind, COARSE_STEPS);
    const double middle = position_error_at_fixed_time(kind, MIDDLE_STEPS);
    const double fine = position_error_at_fixed_time(kind, FINE_STEPS);
    GENESIS_CHECK(coarse > middle);
    GENESIS_CHECK(middle > fine);
    const double first_order = observed_order(coarse, middle);
    const double second_order = observed_order(middle, fine);
    GENESIS_CHECK(first_order > expected_order - ORDER_WINDOW);
    GENESIS_CHECK(first_order < expected_order + ORDER_WINDOW);
    GENESIS_CHECK(second_order > expected_order - ORDER_WINDOW);
    GENESIS_CHECK(second_order < expected_order + ORDER_WINDOW);
}

/// Advances the bodies a fixed number of steps and reports whether every
/// step succeeded.
[[nodiscard]] bool advance_all(genesis::numerical::Integrator& integrator,
                               // cppcheck-suppress constParameterReference
                               std::vector<Body>& bodies, DirectForceEvaluator& evaluator,
                               std::uint64_t steps) {
    for (std::uint64_t step = 0; step < steps; ++step) {
        if (!genesis::numerical::step_integrator(integrator, bodies, evaluator).has_value()) {
            return false;
        }
    }
    return true;
}

/// Flips the velocity of every body.
void flip_velocities(std::vector<Body>& bodies) {
    for (Body& body : bodies) {
        body.velocity = -body.velocity;
    }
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
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator =
        genesis::numerical::make_integrator(IntegratorKind::VELOCITY_VERLET, REVERSAL_TIME_STEP);
    GENESIS_CHECK(integrator.has_value());
    GENESIS_CHECK(advance_all(*integrator, bodies, evaluator, REVERSAL_STEPS));
    flip_velocities(bodies);
    GENESIS_CHECK(advance_all(*integrator, bodies, evaluator, REVERSAL_STEPS));
    flip_velocities(bodies);
    const genesis::math::Tolerance reversal_tolerance{REVERSAL_ATOL, REVERSAL_RTOL};
    GENESIS_CHECK(genesis::math::nearly_equal(bodies.front().position, initial.front().position,
                                              reversal_tolerance));
    GENESIS_CHECK(genesis::math::nearly_equal(bodies.back().position, initial.back().position,
                                              reversal_tolerance));
    GENESIS_CHECK(genesis::math::nearly_equal(bodies.front().velocity, initial.front().velocity,
                                              reversal_tolerance));
}

GENESIS_TEST(convergence, explicit_euler_is_not_time_reversible) {
    // The same procedure with explicit Euler does not return, which
    // documents the method property distinction.
    std::vector<Body> bodies = circular_pair();
    const std::vector<Body> initial = bodies;
    DirectForceEvaluator evaluator{GravityParameters{1.0, 0.0}};
    auto integrator =
        genesis::numerical::make_integrator(IntegratorKind::EXPLICIT_EULER, REVERSAL_TIME_STEP);
    GENESIS_CHECK(integrator.has_value());
    GENESIS_CHECK(advance_all(*integrator, bodies, evaluator, REVERSAL_STEPS));
    flip_velocities(bodies);
    GENESIS_CHECK(advance_all(*integrator, bodies, evaluator, REVERSAL_STEPS));
    flip_velocities(bodies);
    const double error = genesis::math::norm(bodies.front().position - initial.front().position);
    GENESIS_CHECK(error > EULER_REVERSAL_ERROR_FLOOR);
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
