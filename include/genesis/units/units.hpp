// GENESIS units: unit conventions for experiment data.
//
// GENESIS section 8 requires every experiment to declare a unit convention.
// GENESIS 0.1.0 supports SI units and explicitly documented normalized
// units. Normalized units record the reference masses, lengths, and times
// that define the conversion to SI. Normalized values are never displayed
// with SI labels, as required by GENESIS section 8.3.
//
// The simulation computes in the declared units without conversion; the
// convention is metadata that gives the numbers their physical meaning and
// drives every label written to output.

#ifndef GENESIS_UNITS_UNITS_HPP
#define GENESIS_UNITS_UNITS_HPP

#include <cstdint>
#include <string_view>

#include "genesis/core/error.hpp"

namespace genesis::units {

/// Supported unit conventions.
enum class SystemKind : std::uint8_t {
    /// The seven SI base units; GENESIS 0.1.0 uses metre, kilogram, second.
    SI,
    /// Documented normalized units defined by three reference scales.
    NORMALIZED,
};

/// A unit convention. For SI systems all scales are exactly one. For
/// normalized systems a scale is the SI magnitude of one normalized unit:
/// one normalized mass equals mass_scale kilograms, one normalized length
/// equals length_scale metres, and one normalized time equals time_scale
/// seconds.
struct UnitConvention {
    SystemKind kind;
    double mass_scale;
    double length_scale;
    double time_scale;
};

/// SI convention with unit scales.
constexpr UnitConvention si_convention() noexcept {
    return UnitConvention{SystemKind::SI, 1.0, 1.0, 1.0};
}

/// Parses a convention name: "si" or "normalized".
[[nodiscard]] bool parse_system_kind(std::string_view text, SystemKind& kind) noexcept;

/// Validates a convention. Scales must be finite and positive; SI scales
/// must be exactly one. Returns INVALID_INPUT with an explanation otherwise.
[[nodiscard]] core::VoidResult validate_convention(const UnitConvention& convention);

/// Mass label for display. Returns "kg" for SI and "mass unit" for
/// normalized conventions.
[[nodiscard]] constexpr std::string_view mass_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"kg"} : std::string_view{"mass unit"};
}

/// Length label for display. Returns "m" for SI and "length unit" for
/// normalized conventions.
[[nodiscard]] constexpr std::string_view length_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"m"} : std::string_view{"length unit"};
}

/// Time label for display. Returns "s" for SI and "time unit" for
/// normalized conventions.
[[nodiscard]] constexpr std::string_view time_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"s"} : std::string_view{"time unit"};
}

/// Energy label for display, derived from the base labels.
[[nodiscard]] constexpr std::string_view energy_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"J"}
                                  : std::string_view{"mass length^2 time^-2 unit"};
}

/// Momentum label for display, derived from the base labels.
[[nodiscard]] constexpr std::string_view momentum_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"kg m s^-1"}
                                  : std::string_view{"mass length time^-1 unit"};
}

/// Angular momentum label for display, derived from the base labels.
[[nodiscard]] constexpr std::string_view angular_momentum_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"kg m^2 s^-1"}
                                  : std::string_view{"mass length^2 time^-1 unit"};
}

/// Acceleration label for display, derived from the base labels.
[[nodiscard]] constexpr std::string_view acceleration_label(SystemKind kind) noexcept {
    return kind == SystemKind::SI ? std::string_view{"m s^-2"}
                                  : std::string_view{"length time^-2 unit"};
}

} // namespace genesis::units

#endif // GENESIS_UNITS_UNITS_HPP
