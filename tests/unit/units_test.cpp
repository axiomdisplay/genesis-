// GENESIS unit tests: unit conventions.
//
// Expected values follow the definitions in the units header and GENESIS
// section 8. SI scales are exactly one; normalized units carry their
// reference scales; normalized values never use SI labels.

#include "test_framework.hpp"

#include "genesis/units/units.hpp"

using genesis::units::SystemKind;
using genesis::units::UnitConvention;

namespace {

constexpr double TIGHT_ATOL = 1e-15;
constexpr double TIGHT_RTOL = 1e-15;

GENESIS_TEST(units, parse_system_kind) {
    SystemKind kind{};
    GENESIS_CHECK(genesis::units::parse_system_kind("si", kind));
    GENESIS_CHECK(kind == SystemKind::SI);
    GENESIS_CHECK(genesis::units::parse_system_kind("normalized", kind));
    GENESIS_CHECK(kind == SystemKind::NORMALIZED);
    GENESIS_CHECK(!genesis::units::parse_system_kind("SI", kind));
    GENESIS_CHECK(!genesis::units::parse_system_kind("cgs", kind));
    GENESIS_CHECK(!genesis::units::parse_system_kind("", kind));
}

GENESIS_TEST(units, validate_convention) {
    const UnitConvention si = genesis::units::si_convention();
    GENESIS_CHECK(genesis::units::validate_convention(si).has_value());

    // Normalized convention with documented reference scales: one mass unit
    // is 1.989e30 kg, one length unit is 1.496e11 m, one time unit is
    // 5.023e6 s. These are example scales, not claimed measurements.
    const UnitConvention normalized{SystemKind::NORMALIZED, 1.989e30, 1.496e11, 5.023e6};
    GENESIS_CHECK(genesis::units::validate_convention(normalized).has_value());

    const UnitConvention zero_scale{SystemKind::NORMALIZED, 0.0, 1.0, 1.0};
    GENESIS_CHECK(!genesis::units::validate_convention(zero_scale).has_value());

    const UnitConvention negative_scale{SystemKind::NORMALIZED, -1.0, 1.0, 1.0};
    GENESIS_CHECK(!genesis::units::validate_convention(negative_scale).has_value());

    const UnitConvention si_with_scales{SystemKind::SI, 2.0, 1.0, 1.0};
    GENESIS_CHECK(!genesis::units::validate_convention(si_with_scales).has_value());
}

// The label comparison is one flat sequence over the documented label
// set; splitting it would obscure which labels are covered.
// NOLINTBEGIN(readability-function-cognitive-complexity)
GENESIS_TEST(units, labels_distinguish_conventions) {
    GENESIS_CHECK(genesis::units::mass_label(SystemKind::SI) == "kg");
    GENESIS_CHECK(genesis::units::length_label(SystemKind::SI) == "m");
    GENESIS_CHECK(genesis::units::time_label(SystemKind::SI) == "s");
    GENESIS_CHECK(genesis::units::energy_label(SystemKind::SI) == "J");
    // Normalized labels must not reuse SI labels, GENESIS section 8.3.
    const std::string_view normalized_mass = genesis::units::mass_label(SystemKind::NORMALIZED);
    GENESIS_CHECK(normalized_mass != "kg");
    GENESIS_CHECK(normalized_mass.contains("mass"));
    GENESIS_CHECK(genesis::units::length_label(SystemKind::NORMALIZED) != "m");
    GENESIS_CHECK(genesis::units::time_label(SystemKind::NORMALIZED) != "s");
    GENESIS_CHECK(genesis::units::energy_label(SystemKind::NORMALIZED) != "J");
    GENESIS_CHECK(genesis::units::momentum_label(SystemKind::NORMALIZED) != "kg m s^-1");
    GENESIS_CHECK(genesis::units::angular_momentum_label(SystemKind::NORMALIZED) != "kg m^2 s^-1");
    GENESIS_CHECK(genesis::units::acceleration_label(SystemKind::NORMALIZED) != "m s^-2");
}
// NOLINTEND(readability-function-cognitive-complexity)

GENESIS_TEST(units, si_convention_scales_are_one) {
    const UnitConvention si = genesis::units::si_convention();
    GENESIS_CHECK_NEAR(si.mass_scale, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(si.length_scale, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(si.time_scale, 1.0, TIGHT_ATOL, TIGHT_RTOL);
}

} // namespace

GENESIS_TEST_MAIN()
