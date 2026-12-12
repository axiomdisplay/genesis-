// GENESIS experiment: run execution implementation.
//
// The runner advances the state with the selected integrator, records
// trajectory and diagnostics samples at the configured intervals, enforces
// the wall clock limit, and collects provenance. Failures inside the run
// become completion statuses in the output record; allocation failure
// remains the only exception path.
//
// Simulation time is computed as the step index times the step size, which
// avoids accumulating rounding error over a run.
//
// Diagnostics samples perform one additional force evaluation each. The
// cost is deliberate: the diagnostics semantics stay independent of the
// stepping method, because every method must report the acceleration
// field of its current positions. The diagnostics interval controls the
// cost.

#include "genesis/experiment/runner.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/core/log.hpp"
#include "genesis/core/version.hpp"
#include "genesis/data/checksum.hpp"
#include "genesis/data/config.hpp"
#include "genesis/data/output.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/physics/gravity/force.hpp"
#include "genesis/physics/gravity/model.hpp"

namespace genesis::experiment {

namespace {

[[nodiscard]] std::string format_timestamp(std::chrono::system_clock::time_point time) {
    // The format prints whole seconds, so the value is truncated to seconds.
    const auto truncated = std::chrono::floor<std::chrono::seconds>(time);
    return std::format("{:%Y-%m-%dT%H:%M:%S}Z", truncated);
}

[[nodiscard]] bool state_is_finite(const std::vector<physics::gravity::Body>& bodies) {
    return std::all_of(bodies.begin(), bodies.end(), [](const auto& body) {
        return math::is_finite(body.position) && math::is_finite(body.velocity);
    });
}

[[nodiscard]] bool snapshot_is_finite(const physics::gravity::DiagnosticsSnapshot& snapshot) {
    const bool scalars =
        std::isfinite(snapshot.total_mass) && std::isfinite(snapshot.kinetic_energy) &&
        std::isfinite(snapshot.potential_energy) && std::isfinite(snapshot.total_energy) &&
        std::isfinite(snapshot.max_acceleration_magnitude);
    const bool vectors = math::is_finite(snapshot.total_linear_momentum) &&
                         math::is_finite(snapshot.total_angular_momentum);
    const bool minimum = !snapshot.min_pairwise_separation.has_value() ||
                         std::isfinite(*snapshot.min_pairwise_separation);
    return scalars && vectors && minimum;
}

[[nodiscard]] data::BodyRecords snapshot_bodies(std::span<const physics::gravity::Body> bodies) {
    data::BodyRecords records;
    records.masses.reserve(bodies.size());
    records.positions.reserve(bodies.size());
    records.velocities.reserve(bodies.size());
    for (const physics::gravity::Body& body : bodies) {
        records.masses.push_back(body.mass);
        records.positions.push_back(body.position);
        records.velocities.push_back(body.velocity);
    }
    return records;
}

/// Positions and velocities of one state, for trajectory samples that do
/// not repeat the masses.
struct StateVectors {
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> velocities;
};

/// Captures the positions and velocities of all bodies.
[[nodiscard]] StateVectors snapshot_state(std::span<const physics::gravity::Body> bodies) {
    StateVectors state;
    state.positions.reserve(bodies.size());
    state.velocities.reserve(bodies.size());
    for (const physics::gravity::Body& body : bodies) {
        state.positions.push_back(body.position);
        state.velocities.push_back(body.velocity);
    }
    return state;
}

} // namespace

// The run lifecycle is one documented sequence of states and failure
// consequences; splitting it would separate the states from their
// transitions.
// NOLINTBEGIN(readability-function-cognitive-complexity)
core::Result<data::ExperimentOutput> run_experiment(const data::ExperimentConfig& config,
                                                    std::string_view input_checksum) {
    // Defense in depth: configuration validation has already accepted this
    // configuration, so a violation here is an internal error.
    if (!physics::gravity::validate_system(config.bodies, config.model_parameters).has_value()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INTERNAL_ERROR,
                             "The runner received a configuration that fails model validation."));
    }

    physics::gravity::DirectForceEvaluator evaluator{config.model_parameters};
    core::Result<numerical::Integrator> integrator =
        numerical::make_integrator(config.solver_method, config.time_step);
    if (!integrator.has_value()) {
        return std::unexpected(integrator.error());
    }

    const auto start_wall = std::chrono::steady_clock::now();
    const std::string start_timestamp = format_timestamp(std::chrono::system_clock::now());

    data::ExperimentOutput record;
    record.schema_version = std::string{core::OUTPUT_SCHEMA_VERSION};
    record.experiment_name = config.experiment_name;
    record.model = config.model;
    record.model_version = std::string{core::GRAVITY_MODEL_VERSION};
    record.software_version = std::string{core::GENESIS_VERSION};
    const core::BuildInfo build = core::current_build_info();
    record.build = data::BuildRecord{
        std::string{build.compiler},         std::string{build.compiler_version},
        std::string{build.operating_system}, std::string{build.target_processor},
        std::string{build.git_commit},       std::string{build.build_type},
    };
    record.unit_convention = config.unit_convention;
    record.model_parameters = config.model_parameters;
    record.solver_method = config.solver_method;
    record.time_step = config.time_step;
    record.requested_duration = config.duration;
    record.planned_steps = config.planned_steps;
    record.output_format = config.output_format;
    record.backend = config.backend;
    record.precision = config.precision;
    record.threads = config.threads;
    record.limits = config.limits;
    record.input_checksum = std::string{input_checksum};
    record.checksum_algorithm = std::string{data::CHECKSUM_ALGORITHM_ID};
    record.start_timestamp = start_timestamp;
    // Execution contract of GENESIS.md section 14.4: state the
    // reproducibility target and the reduction policy explicitly. The
    // build uses no floating point relaxing flags.
    record.reproducibility_target = "Repeatability for the same executable and hardware.";
    record.reduction_policy = "Serial fixed order reduction on one thread.";
    record.floating_point_flags = "none";
    record.trajectory_interval = config.trajectory_interval;
    record.diagnostics_interval = config.diagnostics_interval;

    std::vector<physics::gravity::Body> bodies{config.bodies};
    std::vector<math::Vec3> accelerations(bodies.size());
    // The planned sample counts are known before the loop, so both sample
    // vectors are reserved once instead of growing by reallocation
    // (IC23 section 6.1): the initial sample, one per interval, and the
    // final step when it does not land on the interval.
    const auto planned_samples = [](std::uint64_t steps, std::uint64_t interval) {
        return 1 + (steps / interval) + ((steps % interval != 0 && steps > 0) ? 1 : 0);
    };
    record.trajectory.reserve(planned_samples(config.planned_steps, config.trajectory_interval));
    record.diagnostics.reserve(planned_samples(config.planned_steps, config.diagnostics_interval));
    // One snapshot fills both the initial state record and the first
    // trajectory sample; the masses are serialized once in the trajectory
    // block, so the sample stores positions and velocities only.
    data::BodyRecords initial_snapshot = snapshot_bodies(bodies);
    record.initial_state = initial_snapshot;
    record.trajectory.push_back(data::TrajectorySample{
        0, 0.0, std::move(initial_snapshot.positions), std::move(initial_snapshot.velocities)});

    // Flags that separate the two failure consequences: whether steps may
    // continue, and whether the current state may be recorded as final.
    // A failed step advance leaves the state partially updated, so it must
    // not be recorded; the initial state is always consistent.
    bool continue_run = true;
    bool state_recordable = true;
    data::CompletionStatus status{data::CompletionKind::COMPLETED,
                                  "All planned steps were executed."};

    // Initial diagnostics sample.
    {
        core::VoidResult evaluation = evaluator.evaluate(bodies, accelerations);
        if (evaluation.has_value()) {
            core::Result<physics::gravity::DiagnosticsSnapshot> snapshot =
                physics::gravity::compute_diagnostics(bodies, config.model_parameters,
                                                      accelerations);
            if (snapshot.has_value() && snapshot_is_finite(*snapshot)) {
                record.diagnostics.push_back(data::DiagnosticsSample{0, 0.0, *snapshot});
            } else {
                status =
                    data::CompletionStatus{data::CompletionKind::NUMERICAL_FAILURE,
                                           "The diagnostics of the initial state are not finite."};
                continue_run = false;
            }
        } else {
            status = data::CompletionStatus{data::CompletionKind::NUMERICAL_FAILURE,
                                            evaluation.error().message};
            continue_run = false;
        }
    }

    core::log::info("experiment",
                    std::format("Run '{}' started: {} bodies, {} planned steps.",
                                config.experiment_name, bodies.size(), config.planned_steps));

    std::uint64_t executed_steps = 0;
    for (std::uint64_t step = 1; continue_run && step <= config.planned_steps; ++step) {
        const core::VoidResult advance = numerical::step_integrator(*integrator, bodies, evaluator);
        if (!advance.has_value()) {
            status = data::CompletionStatus{data::CompletionKind::NUMERICAL_FAILURE,
                                            advance.error().message};
            state_recordable = false;
            break;
        }
        const bool is_final_step = step == config.planned_steps;
        ++executed_steps;

        if (!state_is_finite(bodies)) {
            status =
                data::CompletionStatus{data::CompletionKind::NUMERICAL_FAILURE,
                                       std::format("The state is not finite after step {}.", step)};
            state_recordable = false;
            break;
        }

        if (step % config.diagnostics_interval == 0 || is_final_step) {
            core::VoidResult evaluation = evaluator.evaluate(bodies, accelerations);
            if (evaluation.has_value()) {
                core::Result<physics::gravity::DiagnosticsSnapshot> snapshot =
                    physics::gravity::compute_diagnostics(bodies, config.model_parameters,
                                                          accelerations);
                if (snapshot.has_value() && snapshot_is_finite(*snapshot)) {
                    record.diagnostics.push_back(data::DiagnosticsSample{
                        step, static_cast<double>(step) * config.time_step, *snapshot});
                } else {
                    status = data::CompletionStatus{
                        data::CompletionKind::NUMERICAL_FAILURE,
                        std::format("The diagnostics of step {} are not finite.", step)};
                    break;
                }
            } else {
                status = data::CompletionStatus{data::CompletionKind::NUMERICAL_FAILURE,
                                                evaluation.error().message};
                break;
            }
        }

        if (step % config.trajectory_interval == 0 || is_final_step) {
            StateVectors sampled = snapshot_state(bodies);
            record.trajectory.push_back(data::TrajectorySample{
                step, static_cast<double>(step) * config.time_step, std::move(sampled.positions),
                std::move(sampled.velocities)});
        }

        if (step % WALL_CLOCK_CHECK_INTERVAL == 0 || is_final_step) {
            const std::chrono::duration<double> elapsed =
                std::chrono::steady_clock::now() - start_wall;
            if (elapsed.count() > config.limits.max_wall_clock_seconds) {
                status = data::CompletionStatus{
                    data::CompletionKind::RESOURCE_LIMIT_REACHED,
                    std::format("The wall clock limit of {} seconds was exceeded after "
                                "{} steps.",
                                config.limits.max_wall_clock_seconds, step)};
                core::log::warn("experiment", status.detail);
                break;
            }
        }
    }
    if (status.kind == data::CompletionKind::COMPLETED && config.planned_steps == 0) {
        status = data::CompletionStatus{data::CompletionKind::COMPLETED, "No steps were planned."};
    }

    const auto end_wall = std::chrono::steady_clock::now();
    const std::chrono::duration<double> wall_clock = end_wall - start_wall;
    record.end_timestamp = format_timestamp(std::chrono::system_clock::now());
    record.completion = status;
    if (state_recordable) {
        record.final_state = snapshot_bodies(bodies);
    }
    record.statistics = data::RunStatistics{
        executed_steps,
        static_cast<double>(executed_steps) * config.time_step,
        wall_clock.count(),
        evaluator.evaluation_count(),
        evaluator.pair_interaction_count(),
    };

    core::log::info("experiment", std::format("Run '{}' ended: {} steps executed, status {}.",
                                              config.experiment_name, executed_steps,
                                              data::completion_status_id(status.kind)));
    return record;
    // NOLINTEND(readability-function-cognitive-complexity)
}

} // namespace genesis::experiment
