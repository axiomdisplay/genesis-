// GENESIS experiment: experiment execution.
//
// The experiment engine loads a validated configuration, executes the run,
// collects diagnostics, and produces the output record, following the
// responsibilities of GENESIS section 5.4. It is the only component that
// knows the full run lifecycle; models, solvers, and storage remain
// independent of each other.
//
// Contract: the configuration must satisfy the documented invariants;
// genesis::data::parse_experiment_config produces such configurations, and
// the benchmark command constructs an equivalent one directly. The runner
// performs no user input parsing and never writes files; storage is the
// caller's responsibility.
//
// Determinism: for one binary, one configuration, and the serial execution
// layer, two runs produce identical trajectory and diagnostics values, as
// documented in docs/user-guide/output-format.md. Timestamps differ.

#ifndef GENESIS_EXPERIMENT_RUNNER_HPP
#define GENESIS_EXPERIMENT_RUNNER_HPP

#include <cstdint>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"
#include "genesis/data/config.hpp"
#include "genesis/data/output.hpp"

namespace genesis::experiment {

/// Executes one experiment.
///
/// The input checksum is the integrity checksum of the configuration file
/// and is recorded in provenance. The caller remains the owner of the
/// configuration.
///
/// Failures inside the run are recorded in the returned output record as
/// the completion status, not as an error. The result is an error only
/// when a condition that configuration validation should have caught is
/// detected, which is an internal error.
[[nodiscard]] core::Result<data::ExperimentOutput>
run_experiment(const data::ExperimentConfig& config, std::string_view input_checksum);

/// Estimated wall clock check granularity in steps. The runner checks the
/// wall clock limit once per this many steps, which bounds the limit
/// overshoot to this many steps while keeping the clock query cost out of
/// the per step hot path.
inline constexpr std::uint64_t WALL_CLOCK_CHECK_INTERVAL = 256;

} // namespace genesis::experiment

#endif // GENESIS_EXPERIMENT_RUNNER_HPP
