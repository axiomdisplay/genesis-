// GENESIS gravity model: conservation and run diagnostics.
//
// The diagnostics implement the formulas of GENESIS sections 3.5 and 9.8
// for the stated point mass model. They are diagnostics, not proof of
// physical validity: they assume an isolated system, no external forces,
// and the model configuration recorded in the experiment. The softening
// consistent potential is used when softening is enabled, as required by
// GENESIS section 9.5.
//
// Every diagnostic documents its assumptions and units in the definitions
// returned by diagnostic_definitions, which are also written to experiment
// output (GENESIS section 9.8).

#ifndef GENESIS_PHYSICS_GRAVITY_DIAGNOSTICS_HPP
#define GENESIS_PHYSICS_GRAVITY_DIAGNOSTICS_HPP

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"

namespace genesis::physics::gravity {

/// One sample of the diagnostic quantities.
struct DiagnosticsSnapshot {
    /// Sum of all body masses.
    double total_mass{0.0};
    /// Total linear momentum, sum of m_i v_i.
    Vec3 total_linear_momentum{};
    /// Total angular momentum about the origin, sum of x_i x m_i v_i.
    Vec3 total_angular_momentum{};
    /// Kinetic energy, one half of the sum of m_i |v_i|^2.
    double kinetic_energy{0.0};
    /// Potential energy of the model consistent potential: -G sum m_i m_j
    /// over unordered pairs, with the softening consistent denominator when
    /// softening is enabled.
    double potential_energy{0.0};
    /// Kinetic plus potential energy.
    double total_energy{0.0};
    /// Smallest distance between any two bodies. Absent when fewer than
    /// two bodies exist.
    std::optional<double> min_pairwise_separation;
    /// Largest acceleration magnitude in the provided acceleration buffer.
    double max_acceleration_magnitude{0.0};
};

/// Metadata describing one diagnostic quantity.
struct DiagnosticDefinition {
    std::string_view name;
    std::string_view formula;
    std::string_view assumptions;
    std::string_view units;
};

/// Definitions of every diagnostic written to experiment output. Units in
/// the returned table refer to the SI convention; labels for the actual
/// experiment convention are derived separately.
[[nodiscard]] std::span<const DiagnosticDefinition> diagnostic_definitions() noexcept;

/// Computes one diagnostic sample. The accelerations buffer must match the
/// body count and hold the accelerations of the current positions; callers
/// obtain it from DirectForceEvaluator. One fused O(N^2) pass over the
/// unordered body pairs computes the potential energy and the minimum
/// separation; the remaining quantities are O(N). No allocation happens.
/// Returns INVALID_INPUT when the buffer sizes differ.
[[nodiscard]] core::Result<DiagnosticsSnapshot>
compute_diagnostics(std::span<const Body> bodies, const GravityParameters& parameters,
                    std::span<const Vec3> accelerations);

/// Renders one unit label for the diagnostics table, using the labels of
/// the experiment convention.
[[nodiscard]] std::string diagnostics_unit_label(std::string_view generic_units,
                                                 const units::UnitConvention& convention);

} // namespace genesis::physics::gravity

#endif // GENESIS_PHYSICS_GRAVITY_DIAGNOSTICS_HPP
