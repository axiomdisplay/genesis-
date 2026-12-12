// GENESIS gravity model: diagnostics implementation.
//
// Formulas (GENESIS sections 3.5 and 9.8, Appendix A), for masses m_i,
// positions x_i, velocities v_i, and pairwise distances r_ij:
//
//   P = sum_i m_i v_i
//   L = sum_i x_i x (m_i v_i)
//   T = (1/2) sum_i m_i |v_i|^2
//   U = -G sum_{i < j} m_i m_j / sqrt(r_ij^2 + eps^2)
//   E = T + U
//
// The potential uses the softening consistent denominator so that the
// energy diagnostic matches the softened force law when softening is
// enabled, as required by GENESIS section 9.5.

#include "genesis/physics/gravity/diagnostics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"

namespace genesis::physics::gravity {

namespace {

constexpr std::array<DiagnosticDefinition, 8> DIAGNOSTIC_DEFINITIONS{{
    {"total_mass", "sum_i m_i", "Isolated system; masses are constant during the run.", "kg"},
    {"total_linear_momentum", "sum_i m_i v_i", "Isolated system with no external forces.",
     "kg m s^-1"},
    {"total_angular_momentum", "sum_i x_i x (m_i v_i)",
     "Isolated system; angular momentum about the coordinate origin.", "kg m^2 s^-1"},
    {"kinetic_energy", "(1/2) sum_i m_i |v_i|^2",
     "Point masses without internal degrees of freedom.", "J"},
    {"potential_energy", "-G sum_{i<j} m_i m_j / sqrt(r_ij^2 + eps^2)",
     "Point masses; eps is the recorded softening length, zero for the "
     "exact model.",
     "J"},
    {"total_energy", "kinetic_energy + potential_energy",
     "Isolated system with the model consistent potential.", "J"},
    {"min_pairwise_separation", "min_{i<j} |x_j - x_i|", "Defined when at least two bodies exist.",
     "m"},
    {"max_acceleration_magnitude", "max_i |a_i|", "Acceleration field of the current positions.",
     "m s^-2"},
}};

} // namespace

std::span<const DiagnosticDefinition> diagnostic_definitions() noexcept {
    return {DIAGNOSTIC_DEFINITIONS.data(), DIAGNOSTIC_DEFINITIONS.size()};
}

core::Result<DiagnosticsSnapshot> compute_diagnostics(std::span<const Body> bodies,
                                                      const GravityParameters& parameters,
                                                      std::span<const Vec3> accelerations) {
    if (bodies.size() != accelerations.size()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_INPUT,
                             std::format("The acceleration buffer holds {} entries but the "
                                         "system holds {} bodies.",
                                         accelerations.size(), bodies.size())));
    }

    DiagnosticsSnapshot snapshot{};
    snapshot.total_mass = 0.0;
    snapshot.total_linear_momentum = math::Vec3{0.0, 0.0, 0.0};
    snapshot.total_angular_momentum = math::Vec3{0.0, 0.0, 0.0};
    snapshot.kinetic_energy = 0.0;
    snapshot.potential_energy = 0.0;
    snapshot.max_acceleration_magnitude = 0.0;

    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    // The loop condition bounds every index; the body index names the
    // body in the error messages of the evaluator contract, and the
    // buffer sizes were checked equal above.
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const Body& body = bodies[index];
        snapshot.total_mass += body.mass;
        const math::Vec3 momentum = body.velocity * body.mass;
        snapshot.total_linear_momentum = snapshot.total_linear_momentum + momentum;
        snapshot.total_angular_momentum =
            snapshot.total_angular_momentum + math::cross(body.position, momentum);
        snapshot.kinetic_energy += (0.5 * body.mass) * math::squared_norm(body.velocity);
        // The buffer sizes were checked equal above, so the index is in
        // range for the accelerations as well.
        snapshot.max_acceleration_magnitude =
            std::max(snapshot.max_acceleration_magnitude, math::norm(accelerations[index]));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

    // One fused pass over the unordered body pairs computes the potential
    // energy and the minimum pairwise separation together; both quantities
    // need the same pair separation, so a second pass would recompute it
    // (IC23 section 2.3). The separation of the closest pair is squared
    // during the loop and takes its single square root afterwards, which is
    // bit for bit the value the minimum of the individual roots produces.
    const double softening_squared = parameters.softening_length * parameters.softening_length;
    double min_squared_separation = std::numeric_limits<double>::infinity();
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    // Both loop conditions bound their indices, which name the bodies in
    // the error message.
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            const math::Vec3 separation = bodies[j].position - bodies[i].position;
            const double squared_distance = math::dot(separation, separation);
            if (squared_distance == 0.0 && parameters.softening_length == 0.0) {
                return std::unexpected(core::make_error(
                    core::ErrorCode::COINCIDENT_BODIES,
                    std::format("Bodies {} and {} occupy the same point and the exact "
                                "point mass potential is singular there.",
                                i, j)));
            }
            min_squared_separation = std::min(min_squared_separation, squared_distance);
            const double denominator = std::sqrt(squared_distance + softening_squared);
            snapshot.potential_energy -=
                (parameters.gravitational_constant * bodies[i].mass * bodies[j].mass) / denominator;
        }
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (bodies.size() >= 2) {
        snapshot.min_pairwise_separation = std::sqrt(min_squared_separation);
    } else {
        snapshot.min_pairwise_separation = std::nullopt;
    }
    snapshot.total_energy = snapshot.kinetic_energy + snapshot.potential_energy;
    return snapshot;
}

std::string diagnostics_unit_label(std::string_view generic_units,
                                   const units::UnitConvention& convention) {
    // SI labels are written as they appear in the definitions table. Any
    // other convention replaces SI labels with the documented normalized
    // labels, never with SI labels, as required by GENESIS section 8.3.
    const units::SystemKind kind = convention.kind;
    if (generic_units == "kg") {
        return std::string{units::mass_label(kind)};
    }
    if (generic_units == "m") {
        return std::string{units::length_label(kind)};
    }
    if (generic_units == "s") {
        return std::string{units::time_label(kind)};
    }
    if (generic_units == "J") {
        return std::string{units::energy_label(kind)};
    }
    if (generic_units == "kg m s^-1") {
        return std::string{units::momentum_label(kind)};
    }
    if (generic_units == "kg m^2 s^-1") {
        return std::string{units::angular_momentum_label(kind)};
    }
    if (generic_units == "m s^-2") {
        return std::string{units::acceleration_label(kind)};
    }
    return std::string{generic_units};
}

} // namespace genesis::physics::gravity
