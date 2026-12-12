// GENESIS units: unit convention implementation.

#include "genesis/units/units.hpp"

#include <cmath>
#include <expected>
#include <string_view>

#include "genesis/core/error.hpp"

namespace genesis::units {

bool parse_system_kind(std::string_view text, SystemKind& kind) noexcept {
    if (text == "si") {
        kind = SystemKind::SI;
    } else if (text == "normalized") {
        kind = SystemKind::NORMALIZED;
    } else {
        return false;
    }
    return true;
}

core::VoidResult validate_convention(const UnitConvention& convention) {
    const auto scale_is_valid = [](double value) { return std::isfinite(value) && value > 0.0; };
    if (!scale_is_valid(convention.mass_scale) || !scale_is_valid(convention.length_scale) ||
        !scale_is_valid(convention.time_scale)) {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_INPUT, "Unit reference scales must be finite and positive."));
    }
    if (convention.kind == SystemKind::SI) {
        const bool unit_scales = convention.mass_scale == 1.0 && convention.length_scale == 1.0 &&
                                 convention.time_scale == 1.0;
        if (!unit_scales) {
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_INPUT,
                                 "The SI convention uses unit reference scales; unit scales "
                                 "are defined only for normalized units."));
        }
    }
    return {};
}

} // namespace genesis::units
