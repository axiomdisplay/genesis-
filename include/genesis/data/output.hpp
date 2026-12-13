// GENESIS data: experiment output records.
//
// The output format is a single JSON document defined in
// docs/user-guide/output-format.md. The document carries a schema version;
// readers reject every version they do not support (GENESIS section 13.4).
// Files are written to a temporary path and renamed into place, so a file
// at its final path is a completed write (GENESIS section 13.7).
//
// Doubles are written in the shortest representation that round trips
// exactly, so a save and load cycle reproduces every stored value bit for
// bit.

#ifndef GENESIS_DATA_OUTPUT_HPP
#define GENESIS_DATA_OUTPUT_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/data/config.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"

namespace genesis::data {

/// How a run ended.
enum class CompletionKind : std::uint8_t {
    /// All planned steps were executed.
    COMPLETED,
    /// A numerical failure stopped the run.
    NUMERICAL_FAILURE,
    /// A resource limit stopped the run.
    RESOURCE_LIMIT_REACHED,
};

/// Owned copy of the build identity recorded in an output file. The
/// strings are owned so that a loaded record never references temporary
/// storage.
struct BuildRecord {
    std::string compiler;
    std::string compiler_version;
    std::string operating_system;
    /// Processor architecture the compiler targeted.
    std::string target_processor;
    /// Model of the processor that executed the run, as the operating
    /// system reports it; the empty string where the system exposes no
    /// model (GENESIS section 14.2).
    std::string executing_processor;
    std::string git_commit;
    std::string build_type;
};

/// Completion status with a human readable detail.
struct CompletionStatus {
    CompletionKind kind{CompletionKind::COMPLETED};
    std::string detail;
};

/// One recorded state of all bodies.
struct BodyRecords {
    std::vector<double> masses;
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> velocities;
};

/// One trajectory sample.
struct TrajectorySample {
    std::uint64_t step{0};
    double time{0.0};
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> velocities;
};

/// One diagnostics sample.
struct DiagnosticsSample {
    std::uint64_t step{0};
    double time{0.0};
    physics::gravity::DiagnosticsSnapshot snapshot{};
};

/// Execution statistics of one run.
struct RunStatistics {
    /// Number of executed steps.
    std::uint64_t steps_executed{0};
    /// Simulation time at the end of the run, step count times step size.
    double end_time{0.0};
    /// Wall clock duration of the integration loop in seconds.
    double wall_clock_seconds{0.0};
    /// Acceleration field evaluations, including diagnostics evaluations.
    std::uint64_t force_evaluations{0};
    /// Ordered pair interactions evaluated.
    std::uint64_t pair_interactions{0};
};

/// The complete output record of one experiment run.
struct ExperimentOutput {
    std::string schema_version;
    std::string experiment_name;
    std::string model;
    std::string model_version;
    std::string software_version;
    BuildRecord build;
    units::UnitConvention unit_convention{units::si_convention()};
    physics::gravity::GravityParameters model_parameters{};
    numerical::IntegratorKind solver_method{numerical::IntegratorKind::VELOCITY_VERLET};
    double time_step{0.0};
    double requested_duration{0.0};
    std::uint64_t planned_steps{0};
    /// Trajectory sampling interval in steps.
    std::uint64_t trajectory_interval{1};
    /// Diagnostics sampling interval in steps.
    std::uint64_t diagnostics_interval{1};
    std::string output_format;
    std::string backend;
    std::string precision;
    std::uint64_t threads{1};
    ResourceLimits limits{};
    std::string input_checksum;
    std::string checksum_algorithm;
    std::string start_timestamp;
    std::string end_timestamp;
    /// Reproducibility target of the run, following the execution
    /// contract of GENESIS.md section 14.4: the serial layer promises
    /// repeatability for the same executable and hardware.
    std::string reproducibility_target;
    /// Numerical behavior of reductions: the serial execution layer sums
    /// in one fixed order on one thread.
    std::string reduction_policy;
    /// Floating point relevant compiler flags; empty means none.
    std::string floating_point_flags;
    CompletionStatus completion;
    BodyRecords initial_state;
    std::optional<BodyRecords> final_state;
    std::vector<TrajectorySample> trajectory;
    std::vector<DiagnosticsSample> diagnostics;
    RunStatistics statistics;
};

/// Serializes one output record to JSON text.
[[nodiscard]] std::string serialize_experiment_output(const ExperimentOutput& record);

/// Writes one output record: serializes to a temporary file next to the
/// target path, then renames the file into place. Fails with
/// STORAGE_FAILURE when writing or renaming fails; the temporary file is
/// removed on failure.
[[nodiscard]] core::VoidResult save_experiment_output(const ExperimentOutput& record,
                                                      std::string_view path);

/// Loads and validates one output record. The file is treated as untrusted
/// input: its size is checked against the default output size limit before
/// reading, and the parsed structure is validated against the schema before
/// any allocation proportional to the body or sample count. Fails with
/// UNSUPPORTED_SCHEMA for an unknown schema version and STORAGE_FAILURE for
/// malformed or oversized files.
[[nodiscard]] core::Result<ExperimentOutput> load_experiment_output(std::string_view path);

/// Identifier of a completion kind as written to output: "completed",
/// "numerical_failure", or "resource_limit_reached".
[[nodiscard]] std::string_view completion_status_id(CompletionKind kind) noexcept;

/// One line of the CSV export of the trajectory.
/// Columns: step, time, body_index, mass, position_x, position_y,
/// position_z, velocity_x, velocity_y, velocity_z.
/// Precondition: every trajectory sample holds exactly
/// initial_state.masses.size() positions and velocities. Records produced
/// by the runner and records accepted by the loader satisfy it; the loader
/// rejects any other record.
[[nodiscard]] std::string export_trajectory_csv(const ExperimentOutput& record);

} // namespace genesis::data

#endif // GENESIS_DATA_OUTPUT_HPP
