// GENESIS gravity model: direct pairwise force evaluation implementation.
//
// The acceleration of body i is
//
//   a_i = G sum_{j != i} m_j (x_j - x_i) / (|x_j - x_i|^2 + eps^2)^(3/2)
//
// with eps the softening length. With eps = 0 this is the exact point mass
// model of GENESIS section 9.1; with eps > 0 it is the softened model of
// GENESIS section 9.5. The loop is written for clarity: each target body
// sums its own contributions, which preserves a simple verification story
// for the reference algorithm.

#include "genesis/physics/gravity/force.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <span>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/model.hpp"

namespace genesis::physics::gravity {

namespace {

/// Saturating addition for the observational counters. A run that could
/// push them past the 64 bit range cannot complete within any configured
/// wall clock limit, and saturating keeps the statistic honest instead of
/// wrapping (IC23 section 9.4).
[[nodiscard]] constexpr std::uint64_t saturating_add(std::uint64_t value,
                                                     std::uint64_t addend) noexcept {
    constexpr std::uint64_t MAX = std::numeric_limits<std::uint64_t>::max();
    return value > MAX - addend ? MAX : value + addend;
}

} // namespace

DirectForceEvaluator::DirectForceEvaluator(GravityParameters parameters) noexcept
    : parameters_(parameters) {}

core::VoidResult DirectForceEvaluator::evaluate(std::span<const Body> bodies,
                                                std::span<Vec3> accelerations) {
    if (bodies.size() != accelerations.size()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_INPUT,
                             std::format("The acceleration buffer holds {} entries but the "
                                         "system holds {} bodies.",
                                         accelerations.size(), bodies.size())));
    }
    const auto body_count = static_cast<std::uint64_t>(bodies.size());
    const std::uint64_t interactions = body_count * (body_count == 0 ? 0 : body_count - 1);
    const double softening_squared = parameters_.softening_length * parameters_.softening_length;
    const bool exact_model = parameters_.softening_length == 0.0;

    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    // Both loop conditions bound their indices; the target index names the
    // body in the error messages, and the source index names the other
    // body of the singular pair.
    for (std::size_t target = 0; target < bodies.size(); ++target) {
        Vec3 acceleration{0.0, 0.0, 0.0};
        const Body& target_body = bodies[target];
        for (std::size_t source = 0; source < bodies.size(); ++source) {
            if (source == target) {
                continue;
            }
            const Vec3 separation = bodies[source].position - target_body.position;
            const double squared_distance = math::dot(separation, separation);
            if (exact_model && squared_distance == 0.0) {
                return std::unexpected(core::make_error(
                    core::ErrorCode::COINCIDENT_BODIES,
                    std::format("Bodies {} and {} occupy the same point and the exact point "
                                "mass model is singular there.",
                                target, source)));
            }
            // Denominator (r^2 + eps^2)^(3/2); positive because either the
            // distance is positive or softening regularizes the encounter.
            const double denominator = squared_distance + softening_squared;
            const double inverse_cubed_distance = 1.0 / (denominator * std::sqrt(denominator));
            acceleration =
                acceleration +
                separation *
                    (parameters_.gravitational_constant *
                     bodies[source]
                         .mass * // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                     inverse_cubed_distance);
        }
        if (!math::is_finite(acceleration)) {
            return std::unexpected(core::make_error(
                core::ErrorCode::NON_FINITE_RESULT,
                std::format("The acceleration of body {} is not finite; the system may be "
                            "numerically singular.",
                            target)));
        }
        accelerations[target] = acceleration;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    // The counters record accepted work only: a call that fails part way
    // through the loop does not count as an evaluation and does not count
    // its interactions. One evaluation of N bodies accounts for
    // N * (N - 1) ordered pair interactions; the per evaluation product is
    // bounded because a body entry needs at least fifty bytes of text in
    // the size limited configuration file.
    ++evaluations_;
    pair_interactions_ = saturating_add(pair_interactions_, interactions);
    return {};
}

std::uint64_t DirectForceEvaluator::evaluation_count() const noexcept {
    return evaluations_;
}

std::uint64_t DirectForceEvaluator::pair_interaction_count() const noexcept {
    return pair_interactions_;
}

void DirectForceEvaluator::reset_counters() noexcept {
    evaluations_ = 0;
    pair_interactions_ = 0;
}

const GravityParameters& DirectForceEvaluator::parameters() const noexcept {
    return parameters_;
}

} // namespace genesis::physics::gravity
