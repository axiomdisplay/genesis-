// GENESIS unit tests: diagnostics quantities.
//
// Expected values are analytic computations of the formulas documented in
// the diagnostics header, stated in the case comments. The circular two
// body setup uses normalized units with G = 1, equal masses of one half at
// distance one, and speeds of one half, which places the center of mass at
// rest with |P| = 0, L_z = 0.25, T = 0.125, U = -0.25, E = -0.125.

#include "test_framework.hpp"

#include <algorithm>
#include <cmath>
#include <expected>
#include <span>
#include <string_view>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

using genesis::math::Vec3;
using genesis::physics::gravity::Body;
using genesis::physics::gravity::DirectForceEvaluator;
using genesis::physics::gravity::GravityParameters;

namespace {

constexpr double TIGHT_ATOL = 1e-15;
constexpr double TIGHT_RTOL = 1e-15;
// Third body of the three body separation case: with the bodies at the
// origin and at one on the x axis, this placement completes pair
// distances of 1, 5, and the square root of 26, so the minimum stays 1.
constexpr Vec3 THREE_BODY_POSITION{0.0, 3.0, 4.0};
// Shared position of the coincident bodies case.
constexpr Vec3 COINCIDENT_POSITION{2.0, 3.0, 4.0};
// Lone body of the single body case: mass two, position (1, -2, 3), and
// velocity (0.5, 0, -0.25), which exercise every component of the
// kinetic energy and momentum sums.
constexpr double LONE_BODY_MASS = 2.0;
constexpr Vec3 LONE_BODY_POSITION{1.0, -2.0, 3.0};
constexpr Vec3 LONE_BODY_VELOCITY{0.5, 0.0, -0.25};

std::vector<Body> circular_pair() {
    // Center of mass at the origin; relative distance one; relative speed
    // one; total mass one; gravitational parameter one.
    return std::vector<Body>{
        Body{0.5, Vec3{0.5, 0.0, 0.0}, Vec3{0.0, 0.5, 0.0}},
        Body{0.5, Vec3{-0.5, 0.0, 0.0}, Vec3{0.0, -0.5, 0.0}},
    };
}

GravityParameters parameters() {
    return GravityParameters{1.0, 0.0};
}

genesis::core::Result<genesis::physics::gravity::DiagnosticsSnapshot>
// cppcheck-suppress constParameterReference
compute(std::vector<Body>& bodies) {
    DirectForceEvaluator evaluator{parameters()};
    std::vector<Vec3> accelerations(bodies.size());
    const auto evaluation = evaluator.evaluate(bodies, accelerations);
    if (!evaluation.has_value()) {
        return std::unexpected(evaluation.error());
    }
    return genesis::physics::gravity::compute_diagnostics(bodies, parameters(), accelerations);
}

GENESIS_TEST(diagnostics, circular_pair_energies) {
    std::vector<Body> bodies = circular_pair();
    const auto snapshot = compute(bodies);
    GENESIS_CHECK(snapshot.has_value());
    // T = (1/2)(0.5 * 0.25 + 0.5 * 0.25) = 0.125.
    GENESIS_CHECK_NEAR(snapshot->kinetic_energy, 0.125, TIGHT_ATOL, TIGHT_RTOL);
    // U = -G m m / r = -0.25.
    GENESIS_CHECK_NEAR(snapshot->potential_energy, -0.25, TIGHT_ATOL, TIGHT_RTOL);
    // E = T + U = -0.125.
    GENESIS_CHECK_NEAR(snapshot->total_energy, -0.125, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(diagnostics, circular_pair_momenta) {
    std::vector<Body> bodies = circular_pair();
    const auto snapshot = compute(bodies);
    GENESIS_CHECK(snapshot.has_value());
    // P = 0 by construction.
    GENESIS_CHECK_NEAR(snapshot->total_linear_momentum.x, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(snapshot->total_linear_momentum.y, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(snapshot->total_linear_momentum.z, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    // L = x1 x m v1 + x2 x m v2 = 2 * (0.5 * 0.25) z = 0.25 z.
    GENESIS_CHECK_NEAR(snapshot->total_angular_momentum.x, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(snapshot->total_angular_momentum.y, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(snapshot->total_angular_momentum.z, 0.25, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(diagnostics, circular_pair_acceleration_and_separation) {
    std::vector<Body> bodies = circular_pair();
    const auto snapshot = compute(bodies);
    GENESIS_CHECK(snapshot.has_value());
    // a_1 = G m_2 / r^2 = 0.5, directed toward the second body.
    GENESIS_CHECK_NEAR(snapshot->max_acceleration_magnitude, 0.5, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK(snapshot->min_pairwise_separation.has_value());
    if (snapshot->min_pairwise_separation.has_value()) {
        GENESIS_CHECK_NEAR(*snapshot->min_pairwise_separation, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    }
    // Total mass is one.
    GENESIS_CHECK_NEAR(snapshot->total_mass, 1.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(diagnostics, single_body_case) {
    // A lone body has no potential energy and no pairwise separation.
    std::vector<Body> bodies{
        Body{LONE_BODY_MASS, LONE_BODY_POSITION, LONE_BODY_VELOCITY},
    };
    const auto snapshot = compute(bodies);
    GENESIS_CHECK(snapshot.has_value());
    GENESIS_CHECK_NEAR(snapshot->potential_energy, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    // T = 0.5 * 2 * (0.25 + 0 + 0.0625) = 0.3125.
    GENESIS_CHECK_NEAR(snapshot->kinetic_energy, 0.3125, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK(!snapshot->min_pairwise_separation.has_value());
    GENESIS_CHECK_NEAR(snapshot->max_acceleration_magnitude, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    // P = m v = (1.0, 0.0, -0.5).
    GENESIS_CHECK_NEAR(snapshot->total_linear_momentum.x, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(snapshot->total_linear_momentum.z, -0.5, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(diagnostics, softened_potential_matches_force_law) {
    // With softening eps the potential is U = -G m m / sqrt(r^2 + eps^2);
    // verified independently here from the same formula.
    std::vector<Body> bodies{
        Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, Vec3{1.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
    };
    const GravityParameters softened{1.0, 0.5};
    DirectForceEvaluator evaluator{softened};
    std::vector<Vec3> accelerations(bodies.size());
    GENESIS_CHECK(evaluator.evaluate(bodies, accelerations).has_value());
    const auto snapshot =
        genesis::physics::gravity::compute_diagnostics(bodies, softened, accelerations);
    GENESIS_CHECK(snapshot.has_value());
    const double expected = -1.0 / std::sqrt(1.25);
    GENESIS_CHECK_NEAR(snapshot->potential_energy, expected, 1e-15, 1e-12);
}

GENESIS_TEST(diagnostics, minimum_separation_over_three_bodies) {
    // Placements: pair distances 1 (0,1), 5 (0,2), and the square root of
    // 26 (1,2); minimum is 1.
    std::vector<Body> bodies{
        Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, Vec3{1.0, 0.0, 0.0}, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, THREE_BODY_POSITION, Vec3{0.0, 0.0, 0.0}},
    };
    const auto snapshot = compute(bodies);
    GENESIS_CHECK(snapshot.has_value());
    GENESIS_CHECK(snapshot->min_pairwise_separation.has_value());
    if (snapshot->min_pairwise_separation.has_value()) {
        GENESIS_CHECK_NEAR(*snapshot->min_pairwise_separation, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    }
}

GENESIS_TEST(diagnostics, coincident_bodies_are_rejected) {
    // The exact potential is singular at zero separation; the diagnostics
    // must report the model domain error instead of a non finite energy.
    std::vector<Body> bodies{
        Body{1.0, COINCIDENT_POSITION, Vec3{0.0, 0.0, 0.0}},
        Body{1.0, COINCIDENT_POSITION, Vec3{0.0, 0.0, 0.0}},
    };
    DirectForceEvaluator evaluator{parameters()};
    std::vector<Vec3> accelerations(bodies.size());
    const auto result = evaluator.evaluate(bodies, accelerations);
    GENESIS_CHECK(!result.has_value());
    GENESIS_CHECK(result.error().code == genesis::core::ErrorCode::COINCIDENT_BODIES);
}

/// Checks that every quantity named by GENESIS section 9.8 has a
/// definition.
void check_named_definitions(
    std::span<const genesis::physics::gravity::DiagnosticDefinition> definitions) {
    const auto named = [definitions](std::string_view name) {
        return std::ranges::any_of(
            definitions, [name](const auto& definition) { return definition.name == name; });
    };
    GENESIS_CHECK(named("total_energy"));
    GENESIS_CHECK(named("min_pairwise_separation"));
    GENESIS_CHECK(named("max_acceleration_magnitude"));
}

GENESIS_TEST(diagnostics, definitions_document_units_and_assumptions) {
    const std::span<const genesis::physics::gravity::DiagnosticDefinition> definitions =
        genesis::physics::gravity::diagnostic_definitions();
    GENESIS_CHECK(definitions.size() == 8);
    for (const auto& definition : definitions) {
        GENESIS_CHECK(!definition.name.empty());
        GENESIS_CHECK(!definition.formula.empty());
        GENESIS_CHECK(!definition.assumptions.empty());
        GENESIS_CHECK(!definition.units.empty());
    }
    check_named_definitions(definitions);
}

} // namespace

GENESIS_TEST_MAIN()
