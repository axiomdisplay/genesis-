// GENESIS gravity model: bodies, parameters, and state validation.
//
// The model represents a finite collection of point masses in three
// dimensional Euclidean space interacting through Newtonian gravity, as
// specified in GENESIS section 9.1. The governing equations are documented
// in docs/science/gravity-model.md.
//
// Layout note: bodies are stored as an array of structures for clarity, as
// permitted by GENESIS section 9.2. A structure of arrays layout may be
// introduced later if benchmarks justify the change.
//
// Ownership: Body and SystemState are value types. Validation is performed
// before simulation begins, as required by GENESIS section 9.3; invalid
// input produces a clear error and is never silently replaced with
// defaults.

#ifndef GENESIS_PHYSICS_GRAVITY_MODEL_HPP
#define GENESIS_PHYSICS_GRAVITY_MODEL_HPP

#include <span>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"

namespace genesis::physics::gravity {

using genesis::math::Vec3;

/// One massive point particle.
struct Body {
    double mass{0.0};
    Vec3 position{};
    Vec3 velocity{};
};

/// Parameters of the Newtonian point mass model.
struct GravityParameters {
    /// Gravitational constant in the declared unit convention. Must be
    /// finite and positive.
    double gravitational_constant{0.0};
    /// Softening length in the declared length unit. Zero selects the exact
    /// point mass model; a positive value selects the softened model of
    /// GENESIS section 9.5 and must be recorded in experiment metadata.
    double softening_length{0.0};
};

/// Validates model parameters: G finite and positive, softening length
/// finite and not negative. Returns INVALID_INPUT with an explanation
/// otherwise.
[[nodiscard]] core::VoidResult validate_parameters(const GravityParameters& parameters);

/// Validates a collection of bodies: at least one body, every mass finite
/// and strictly positive, every position and velocity finite. Returns
/// INVALID_INPUT with an explanation otherwise. The body count limit comes
/// from the experiment resource limits and is checked by the configuration
/// layer.
[[nodiscard]] core::VoidResult validate_bodies(std::span<const Body> bodies);

/// Validates parameters and bodies together.
[[nodiscard]] core::VoidResult validate_system(std::span<const Body> bodies,
                                               const GravityParameters& parameters);

} // namespace genesis::physics::gravity

#endif // GENESIS_PHYSICS_GRAVITY_MODEL_HPP
