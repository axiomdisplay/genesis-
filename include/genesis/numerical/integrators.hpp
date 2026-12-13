// GENESIS numerical: fixed step integrators for separable mechanical
// systems.
//
// Three methods are implemented, each with the exact variant documented in
// docs/numerical-methods/. Velocity Verlet is the default orbital
// integrator, as required by GENESIS section 10.4 and ADR-004; section 10.2
// forbids explicit Euler as the default. The two Euler methods are
// comparison methods.
//
// Contract: an integrator advances the bodies in place, one fixed step per
// call, using the provided evaluator for acceleration field evaluations.
// The evaluator must outlive the integrator. The body count must remain
// constant across steps; a change is reported as INVALID_INPUT. On step
// failure the state is partially advanced and is not usable; the run must
// stop, as documented in docs/user-guide/output-format.md.
//
// Precision: all state is IEEE 754 binary64 (GENESIS section 7.3).
// Thread safety: not thread safe; execution is single threaded.

#ifndef GENESIS_NUMERICAL_INTEGRATORS_HPP
#define GENESIS_NUMERICAL_INTEGRATORS_HPP

#include <cstdint>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

namespace genesis::numerical {

/// Implemented integration methods.
enum class IntegratorKind : std::uint8_t {
    VELOCITY_VERLET,
    SEMI_IMPLICIT_EULER,
    EXPLICIT_EULER,
};

/// Parses a method name: "velocity_verlet", "semi_implicit_euler", or
/// "explicit_euler".
[[nodiscard]] bool parse_integrator_kind(std::string_view text, IntegratorKind& kind) noexcept;

/// Method name as written in configuration and output.
[[nodiscard]] std::string_view integrator_name(IntegratorKind kind) noexcept;

/// Documented properties of a method, as required by GENESIS section 10.6.
/// A property is stated only when it applies to the exact implemented
/// scheme and supported problem class.
struct IntegratorProperties {
    /// Common name of the exact variant.
    std::string_view name;
    /// Global order of accuracy on smooth problems.
    int order{1};
    /// True; all implemented methods are fixed step.
    bool fixed_step{true};
    /// True when the exact scheme is symplectic for separable Hamiltonian
    /// problems.
    bool symplectic{false};
    /// True when the exact scheme is self adjoint in time.
    bool time_reversible{false};
    /// True when the method evaluates only known state.
    bool explicit_method{true};
    /// True when the method provides a local error estimate; false for
    /// every method of this version.
    bool has_local_error_estimate{false};
    /// Problem class the scheme is intended for.
    std::string_view problem_class;
    /// Known limitations of the implemented scheme.
    std::string_view limitations;
};

/// Properties of one method.
[[nodiscard]] IntegratorProperties integrator_properties(IntegratorKind kind) noexcept;

/// Velocity Verlet for separable second order systems, exact variant:
///   a_n     = a(x_n)
///   x_{n+1} = x_n + h v_n + (h^2 / 2) a_n
///   a_{n+1} = a(x_{n+1})
///   v_{n+1} = v_n + (h / 2) (a_n + a_{n+1})
/// The acceleration at the current positions is cached between steps, so a
/// steady state run costs one field evaluation per step.
class VelocityVerlet {
public:
    /// Validates the step size: finite and positive.
    [[nodiscard]] static core::Result<VelocityVerlet> create(double time_step);

    /// Advances the bodies by one step. See the file contract for the error
    /// and state behavior.
    [[nodiscard]] core::VoidResult step(std::span<physics::gravity::Body> bodies,
                                        physics::gravity::DirectForceEvaluator& evaluator);

private:
    explicit VelocityVerlet(double time_step) noexcept;
    double time_step_;
    std::vector<math::Vec3> current_accelerations_;
    std::vector<math::Vec3> next_accelerations_;
};

/// Semi implicit Euler, exact variant (velocity first, then position):
///   v_{n+1} = v_n + h a(x_n)
///   x_{n+1} = x_n + h v_{n+1}
class SemiImplicitEuler {
public:
    /// Validates the step size: finite and positive.
    [[nodiscard]] static core::Result<SemiImplicitEuler> create(double time_step);

    /// Advances the bodies by one step. See the file contract for the error
    /// and state behavior.
    [[nodiscard]] core::VoidResult step(std::span<physics::gravity::Body> bodies,
                                        physics::gravity::DirectForceEvaluator& evaluator);

private:
    explicit SemiImplicitEuler(double time_step) noexcept;
    double time_step_;
    std::vector<math::Vec3> accelerations_;
};

/// Explicit Euler for the first order form of the system:
///   x_{n+1} = x_n + h v_n
///   v_{n+1} = v_n + h a(x_n)
/// This method is not suitable for long term conservative orbital
/// simulation and is provided for comparison only.
class ExplicitEuler {
public:
    /// Validates the step size: finite and positive.
    [[nodiscard]] static core::Result<ExplicitEuler> create(double time_step);

    /// Advances the bodies by one step. See the file contract for the error
    /// and state behavior.
    [[nodiscard]] core::VoidResult step(std::span<physics::gravity::Body> bodies,
                                        physics::gravity::DirectForceEvaluator& evaluator);

private:
    explicit ExplicitEuler(double time_step) noexcept;
    double time_step_;
    std::vector<math::Vec3> accelerations_;
};

/// One selected integrator.
using Integrator = std::variant<VelocityVerlet, SemiImplicitEuler, ExplicitEuler>;

/// Constructs the selected integrator with a validated step size.
[[nodiscard]] core::Result<Integrator> make_integrator(IntegratorKind kind, double time_step);

/// Advances the selected integrator by one step.
[[nodiscard]] core::VoidResult step_integrator(Integrator& integrator,
                                               std::span<physics::gravity::Body> bodies,
                                               physics::gravity::DirectForceEvaluator& evaluator);

} // namespace genesis::numerical

#endif // GENESIS_NUMERICAL_INTEGRATORS_HPP
