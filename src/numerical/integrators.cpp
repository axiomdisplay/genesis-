// GENESIS numerical: integrator implementations.
//
// Each method implements the exact variant documented in its method page
// under docs/numerical-methods/. The step functions mutate the body state
// in place and delegate force evaluation to the caller supplied evaluator,
// which lets the runner count every evaluation.

#include "genesis/numerical/integrators.hpp"

#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

namespace genesis::numerical {

namespace {

/// Validates a step size for every method: finite and positive.
[[nodiscard]] core::VoidResult validate_time_step(double time_step) {
    if (!std::isfinite(time_step) || time_step <= 0.0) {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_INPUT,
            "The time step must be finite and positive for fixed step integration."));
    }
    return {};
}

/// Checks that the acceleration buffer matches the body count and reports
/// INVALID_INPUT otherwise.
[[nodiscard]] core::VoidResult validate_buffer(std::span<math::Vec3> accelerations,
                                               std::size_t body_count) {
    if (accelerations.size() != body_count) {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_INPUT,
            std::format("The internal acceleration buffer holds {} entries but the system "
                        "holds {} bodies; the body count must stay constant during a run.",
                        accelerations.size(), body_count)));
    }
    return {};
}

} // namespace

bool parse_integrator_kind(std::string_view text, IntegratorKind& kind) noexcept {
    if (text == "velocity_verlet") {
        kind = IntegratorKind::VELOCITY_VERLET;
    } else if (text == "semi_implicit_euler") {
        kind = IntegratorKind::SEMI_IMPLICIT_EULER;
    } else if (text == "explicit_euler") {
        kind = IntegratorKind::EXPLICIT_EULER;
    } else {
        return false;
    }
    return true;
}

std::string_view integrator_name(IntegratorKind kind) noexcept {
    switch (kind) {
    case IntegratorKind::VELOCITY_VERLET:
        return "velocity_verlet";
    case IntegratorKind::SEMI_IMPLICIT_EULER:
        return "semi_implicit_euler";
    case IntegratorKind::EXPLICIT_EULER:
        return "explicit_euler";
    }
    return "velocity_verlet";
}

IntegratorProperties integrator_properties(IntegratorKind kind) noexcept {
    switch (kind) {
    case IntegratorKind::VELOCITY_VERLET:
        return IntegratorProperties{
            /*name=*/"velocity_verlet",
            /*order=*/2,
            /*fixed_step=*/true,
            /*symplectic=*/true,
            /*time_reversible=*/true,
            /*explicit_method=*/true,
            /*has_local_error_estimate=*/false,
            /*problem_class=*/
            "Separable Hamiltonian systems with position dependent forces.",
            /*limitations=*/
            "Fixed step; close encounters may require a much smaller step, and "
            "changing the step size naively destroys the symplectic property. Phase "
            "error accumulates and the method does not validate the physical model.",
        };
    case IntegratorKind::SEMI_IMPLICIT_EULER:
        return IntegratorProperties{
            /*name=*/"semi_implicit_euler",
            /*order=*/1,
            /*fixed_step=*/true,
            /*symplectic=*/true,
            /*time_reversible=*/false,
            /*explicit_method=*/true,
            /*has_local_error_estimate=*/false,
            /*problem_class=*/
            "Separable Hamiltonian systems; comparison method.",
            /*limitations=*/
            "First order; larger long term energy error than velocity Verlet for the "
            "same step size.",
        };
    case IntegratorKind::EXPLICIT_EULER:
        return IntegratorProperties{
            /*name=*/"explicit_euler",
            /*order=*/1,
            /*fixed_step=*/true,
            /*symplectic=*/false,
            /*time_reversible=*/false,
            /*explicit_method=*/true,
            /*has_local_error_estimate=*/false,
            /*problem_class=*/
            "Non stiff first order systems; comparison method.",
            /*limitations=*/
            "Unsuitable for long term conservative orbital simulation; energy drifts "
            "systematically. Not a default orbital integrator.",
        };
    }
    return IntegratorProperties{"velocity_verlet", 2, true, true, true, true, false, "", ""};
}

VelocityVerlet::VelocityVerlet(double time_step) noexcept : time_step_(time_step) {}

core::Result<VelocityVerlet> VelocityVerlet::create(double time_step) {
    const core::VoidResult validation = validate_time_step(time_step);
    if (!validation.has_value()) {
        return std::unexpected(validation.error());
    }
    return VelocityVerlet{time_step};
}

core::VoidResult VelocityVerlet::step(std::span<physics::gravity::Body> bodies,
                                      physics::gravity::DirectForceEvaluator& evaluator) {
    if (current_accelerations_.empty()) {
        // First step: evaluate the acceleration field at the current
        // positions and keep it for the position update. The buffer stays
        // empty until the evaluation succeeds, so an empty buffer always
        // marks an unevaluated field.
        current_accelerations_.assign(bodies.size(), math::Vec3{});
        if (const core::VoidResult evaluation = evaluator.evaluate(bodies, current_accelerations_);
            !evaluation.has_value()) {
            current_accelerations_.clear();
            return evaluation;
        }
    } else if (const core::VoidResult buffer_check =
                   validate_buffer(current_accelerations_, bodies.size());
               !buffer_check.has_value()) {
        return buffer_check;
    }
    const double half_step_squared = 0.5 * time_step_ * time_step_;
    for (auto&& [body, acceleration] : std::views::zip(bodies, current_accelerations_)) {
        body.position =
            body.position + (body.velocity * time_step_) + (acceleration * half_step_squared);
    }
    next_accelerations_.assign(bodies.size(), math::Vec3{});
    if (const core::VoidResult evaluation = evaluator.evaluate(bodies, next_accelerations_);
        !evaluation.has_value()) {
        next_accelerations_.clear();
        return evaluation;
    }
    const double half_step = 0.5 * time_step_;
    for (auto&& [body, current, next] :
         std::views::zip(bodies, current_accelerations_, next_accelerations_)) {
        body.velocity = body.velocity + ((current + next) * half_step);
    }
    current_accelerations_.swap(next_accelerations_);
    return {};
}

SemiImplicitEuler::SemiImplicitEuler(double time_step) noexcept : time_step_(time_step) {}

core::Result<SemiImplicitEuler> SemiImplicitEuler::create(double time_step) {
    const core::VoidResult validation = validate_time_step(time_step);
    if (!validation.has_value()) {
        return std::unexpected(validation.error());
    }
    return SemiImplicitEuler{time_step};
}

core::VoidResult SemiImplicitEuler::step(std::span<physics::gravity::Body> bodies,
                                         physics::gravity::DirectForceEvaluator& evaluator) {
    if (accelerations_.empty()) {
        accelerations_.assign(bodies.size(), math::Vec3{});
    } else if (const core::VoidResult buffer_check = validate_buffer(accelerations_, bodies.size());
               !buffer_check.has_value()) {
        return buffer_check;
    }
    if (const core::VoidResult evaluation = evaluator.evaluate(bodies, accelerations_);
        !evaluation.has_value()) {
        // The buffer stays empty after a failed evaluation, so a later call
        // re evaluates instead of using zeros.
        accelerations_.clear();
        return evaluation;
    }
    for (auto&& [body, acceleration] : std::views::zip(bodies, accelerations_)) {
        body.velocity = body.velocity + (acceleration * time_step_);
        body.position = body.position + (body.velocity * time_step_);
    }
    return {};
}

ExplicitEuler::ExplicitEuler(double time_step) noexcept : time_step_(time_step) {}

core::Result<ExplicitEuler> ExplicitEuler::create(double time_step) {
    const core::VoidResult validation = validate_time_step(time_step);
    if (!validation.has_value()) {
        return std::unexpected(validation.error());
    }
    return ExplicitEuler{time_step};
}

core::VoidResult ExplicitEuler::step(std::span<physics::gravity::Body> bodies,
                                     physics::gravity::DirectForceEvaluator& evaluator) {
    if (accelerations_.empty()) {
        accelerations_.assign(bodies.size(), math::Vec3{});
    } else if (const core::VoidResult buffer_check = validate_buffer(accelerations_, bodies.size());
               !buffer_check.has_value()) {
        return buffer_check;
    }
    if (const core::VoidResult evaluation = evaluator.evaluate(bodies, accelerations_);
        !evaluation.has_value()) {
        // The buffer stays empty after a failed evaluation, so a later call
        // re evaluates instead of using zeros.
        accelerations_.clear();
        return evaluation;
    }
    for (auto&& [body, acceleration] : std::views::zip(bodies, accelerations_)) {
        body.position = body.position + (body.velocity * time_step_);
        body.velocity = body.velocity + (acceleration * time_step_);
    }
    return {};
}

core::Result<Integrator> make_integrator(IntegratorKind kind, double time_step) {
    switch (kind) {
    case IntegratorKind::VELOCITY_VERLET: {
        core::Result<VelocityVerlet> integrator = VelocityVerlet::create(time_step);
        if (!integrator.has_value()) {
            return std::unexpected(integrator.error());
        }
        return Integrator{std::move(*integrator)};
    }
    case IntegratorKind::SEMI_IMPLICIT_EULER: {
        core::Result<SemiImplicitEuler> integrator = SemiImplicitEuler::create(time_step);
        if (!integrator.has_value()) {
            return std::unexpected(integrator.error());
        }
        return Integrator{std::move(*integrator)};
    }
    case IntegratorKind::EXPLICIT_EULER: {
        core::Result<ExplicitEuler> integrator = ExplicitEuler::create(time_step);
        if (!integrator.has_value()) {
            return std::unexpected(integrator.error());
        }
        return Integrator{std::move(*integrator)};
    }
    }
    return std::unexpected(
        core::make_error(core::ErrorCode::INTERNAL_ERROR, "Unknown integrator kind."));
}

core::VoidResult step_integrator(Integrator& integrator, std::span<physics::gravity::Body> bodies,
                                 physics::gravity::DirectForceEvaluator& evaluator) {
    return std::visit([&](auto& selected) { return selected.step(bodies, evaluator); }, integrator);
}

} // namespace genesis::numerical
