// GENESIS data: experiment configuration.
//
// The configuration format is a strict subset of TOML 1.0 defined by the
// schema in docs/user-guide/configuration-schema.md. GENESIS section 13.2
// requires exactly one configuration format; no other format is accepted.
// Unknown keys, unsupported syntax, and schema violations are rejected with
// an error naming the offending line; values are never silently replaced
// with defaults.
//
// The schema is versioned. A file whose schema version is not supported is
// rejected with UNSUPPORTED_SCHEMA as required by GENESIS section 13.4.

#ifndef GENESIS_DATA_CONFIG_HPP
#define GENESIS_DATA_CONFIG_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"

namespace genesis::data {

/// Safety limits that bound resource consumption. The defaults are explicit
/// limits chosen so that an ordinary machine is not exhausted by an
/// accidental run; every value can be overridden in the limits table of the
/// configuration. See GENESIS section 23.2.
struct ResourceLimits {
    /// Maximum accepted body count.
    std::uint64_t max_bodies;
    /// Maximum accepted number of integration steps in one run.
    std::uint64_t max_steps;
    /// Maximum accepted number of recorded trajectory samples.
    std::uint64_t max_output_samples;
    /// Maximum wall clock duration of one run in seconds.
    double max_wall_clock_seconds;
    /// Maximum accepted size of one output file in bytes.
    std::uint64_t max_output_file_bytes;
};

/// Default resource limits. Each value is an explicit safety limit, not a
/// measured hardware property, and each one is the documented default of
/// the limits table in docs/user-guide/configuration-schema.md.
inline constexpr std::uint64_t DEFAULT_MAX_BODIES = 10000;
inline constexpr std::uint64_t DEFAULT_MAX_STEPS = 10000000;
inline constexpr std::uint64_t DEFAULT_MAX_OUTPUT_SAMPLES = 1000000;
inline constexpr double DEFAULT_MAX_WALL_CLOCK_SECONDS = 600.0;
inline constexpr std::uint64_t DEFAULT_MAX_OUTPUT_FILE_BYTES = 1073741824ULL; // 2^30

constexpr ResourceLimits default_resource_limits() noexcept {
    return ResourceLimits{
        DEFAULT_MAX_BODIES,
        DEFAULT_MAX_STEPS,
        DEFAULT_MAX_OUTPUT_SAMPLES,
        DEFAULT_MAX_WALL_CLOCK_SECONDS,
        DEFAULT_MAX_OUTPUT_FILE_BYTES,
    };
}

/// Largest integer accepted for schema integer fields. All integers that
/// are echoed in output files must round trip through JSON numbers, which
/// are represented as doubles; 2^53 is the exact integer bound of binary64.
inline constexpr std::uint64_t MAX_SCHEMA_INTEGER = 9007199254740992ULL;

/// Largest accepted configuration file in bytes. An explicit safety limit
/// that bounds parsing memory; body tables for the default body limit
/// occupy far less.
inline constexpr std::uint64_t MAX_CONFIG_FILE_BYTES = 16777216ULL;

/// One fully validated experiment configuration.
struct ExperimentConfig {
    /// Schema version; always CONFIG_SCHEMA_VERSION for accepted files.
    std::string schema_version;
    /// Experimenter supplied name, non empty.
    std::string experiment_name;
    /// Model identifier; always GRAVITY_MODEL_ID in GENESIS 0.1.0.
    std::string model;
    /// Declared unit convention.
    units::UnitConvention unit_convention{units::si_convention()};
    /// Model parameters.
    physics::gravity::GravityParameters model_parameters;
    /// Integration method.
    numerical::IntegratorKind solver_method{numerical::IntegratorKind::VELOCITY_VERLET};
    /// Fixed integration step in the declared time unit. Finite and
    /// positive.
    double time_step{0.0};
    /// Requested integration duration in the declared time unit. Finite
    /// and not negative.
    double duration{0.0};
    /// Record a trajectory sample every this many steps; at least one.
    std::uint64_t trajectory_interval{1};
    /// Record a diagnostics sample every this many steps; at least one.
    std::uint64_t diagnostics_interval{1};
    /// Output format; always "json" in GENESIS 0.1.0.
    std::string output_format;
    /// Execution backend; always "cpu" in GENESIS 0.1.0.
    std::string backend;
    /// State precision; always "float64" in GENESIS 0.1.0.
    std::string precision;
    /// Execution thread count; always one in GENESIS 0.1.0.
    std::uint64_t threads{1};
    /// Effective resource limits.
    ResourceLimits limits{};
    /// Initial bodies.
    std::vector<physics::gravity::Body> bodies;
    /// Planned number of steps: ceil(duration / time_step).
    std::uint64_t planned_steps{0};
    /// Planned number of trajectory samples including the initial sample.
    std::uint64_t planned_samples{0};
};

/// Parses and validates one configuration. The text must be valid UTF-8.
/// On failure returns INVALID_CONFIGURATION for schema violations,
/// INVALID_INPUT for model contract violations, UNSUPPORTED_SCHEMA for a
/// schema version this software does not accept, or RESOURCE_LIMIT_EXCEEDED
/// when the plan exceeds the configured limits. The message names the
/// offending line when the text is at fault.
[[nodiscard]] core::Result<ExperimentConfig> parse_experiment_config(std::string_view text);

/// Samples recorded by a run for one interval: the initial sample, one
/// sample per interval, and the final step when it does not land on the
/// interval. The configuration planner and the run reserve their sample
/// buffers with the same count, so the plan and the reserve cannot drift
/// apart.
[[nodiscard]] std::uint64_t sample_count(std::uint64_t steps, std::uint64_t interval) noexcept;

} // namespace genesis::data

#endif // GENESIS_DATA_CONFIG_HPP
