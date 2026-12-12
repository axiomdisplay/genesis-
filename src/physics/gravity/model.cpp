// GENESIS gravity model: input validation implementation.

#include "genesis/physics/gravity/model.hpp"

#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <span>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"

namespace genesis::physics::gravity {

core::VoidResult validate_parameters(const GravityParameters& parameters) {
    if (!std::isfinite(parameters.gravitational_constant) ||
        parameters.gravitational_constant <= 0.0) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_INPUT,
                             "The gravitational constant must be finite and positive."));
    }
    if (!std::isfinite(parameters.softening_length) || parameters.softening_length < 0.0) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_INPUT,
                             "The softening length must be finite and not negative."));
    }
    return {};
}

core::VoidResult validate_bodies(std::span<const Body> bodies) {
    if (bodies.empty()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_INPUT, "At least one body is required."));
    }
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        // The loop condition bounds the index; the index itself names the
        // offending body in the error messages.
        const Body& body =
            bodies[index]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (!std::isfinite(body.mass) || body.mass <= 0.0) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_INPUT,
                std::format("Body {} has a mass that is not finite and positive.", index)));
        }
        if (!math::is_finite(body.position)) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_INPUT,
                std::format("Body {} has a position component that is not finite.", index)));
        }
        if (!math::is_finite(body.velocity)) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_INPUT,
                std::format("Body {} has a velocity component that is not finite.", index)));
        }
    }
    return {};
}

core::VoidResult validate_system(std::span<const Body> bodies,
                                 const GravityParameters& parameters) {
    const core::VoidResult parameters_result = validate_parameters(parameters);
    if (!parameters_result.has_value()) {
        return parameters_result;
    }
    return validate_bodies(bodies);
}

} // namespace genesis::physics::gravity
