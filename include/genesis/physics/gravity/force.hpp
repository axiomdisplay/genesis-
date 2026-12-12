// GENESIS gravity model: direct pairwise force evaluation.
//
// This evaluator implements direct summation of the Newtonian pairwise
// acceleration, GENESIS sections 9.1 and 9.6, with the optional softening of
// section 9.5. Direct summation is the reference algorithm; it must remain
// available even when faster approximations are introduced (GENESIS
// ADR-003).
//
// Complexity: time is O(N^2) per evaluation in the body count N, with no
// allocation. Space is O(1) beyond the caller provided output buffer.
//
// Contract: accelerations must have exactly as many elements as bodies. The
// evaluator reads the body positions and writes one acceleration per body;
// it does not modify the bodies and stores no references to them.
// Concurrent calls on the same evaluator are not safe; the GENESIS 0.1.0
// execution layer is single threaded.
//
// The evaluator counts evaluations and pair interactions. Counters are
// observational run statistics, not model state, and are reported in
// experiment output.

#ifndef GENESIS_PHYSICS_GRAVITY_FORCE_HPP
#define GENESIS_PHYSICS_GRAVITY_FORCE_HPP

#include <cstdint>
#include <span>

#include "genesis/core/error.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/physics/gravity/model.hpp"

namespace genesis::physics::gravity {

/// Direct O(N^2) acceleration evaluator.
class DirectForceEvaluator {
public:
    /// Stores a copy of the model parameters. The parameters are validated
    /// by validate_parameters before construction; construction itself
    /// performs no validation and no allocation.
    explicit DirectForceEvaluator(GravityParameters parameters) noexcept;

    /// Computes the acceleration of every body. On success the output
    /// buffer holds one acceleration per body, in input order, and the
    /// success path performs no allocation. On failure the output buffer
    /// contents are unspecified and an error is returned: INVALID_INPUT
    /// when buffer sizes differ, COINCIDENT_BODIES when two bodies occupy
    /// the same point in the exact model, or NON_FINITE_RESULT when a
    /// computed acceleration is not finite. Error messages are allocated on
    /// the failure path only.
    [[nodiscard]] core::VoidResult evaluate(std::span<const Body> bodies,
                                            std::span<Vec3> accelerations);

    /// Number of accepted acceleration field evaluations. A call rejected
    /// for a buffer size mismatch or one that fails part way through does
    /// not count.
    [[nodiscard]] std::uint64_t evaluation_count() const noexcept;

    /// Number of evaluated body pair interactions of the accepted calls.
    /// One evaluation of N bodies accounts for N * (N - 1) ordered pair
    /// interactions.
    [[nodiscard]] std::uint64_t pair_interaction_count() const noexcept;

    /// Resets the counters to zero.
    void reset_counters() noexcept;

    /// Stored model parameters.
    [[nodiscard]] const GravityParameters& parameters() const noexcept;

private:
    GravityParameters parameters_;
    std::uint64_t evaluations_{0};
    std::uint64_t pair_interactions_{0};
};

} // namespace genesis::physics::gravity

#endif // GENESIS_PHYSICS_GRAVITY_FORCE_HPP
