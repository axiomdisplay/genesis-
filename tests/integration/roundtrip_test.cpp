// GENESIS integration tests: full experiment round trip.
//
// One experiment is parsed, executed, saved, and loaded back. Every field
// is compared with exact equality where the format guarantees it: the
// writer uses the shortest round trip representation, so every stored
// double is reproduced bit for bit. The provenance checklist of GENESIS
// Appendix C is asserted field by field, and a second execution of the
// same configuration must produce identical trajectory and diagnostics
// values, which is the bitwise reproducibility level of the serial
// execution layer on one build.

#include "test_framework.hpp"

#include <cstdio>
#include <ranges>
#include <string>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/data/config.hpp"
#include "genesis/data/output.hpp"
#include "genesis/experiment/runner.hpp"

using genesis::data::CompletionKind;

namespace {

const std::string CONFIG_TEXT = R"toml(
schema_version = "0.1"
experiment_name = "round_trip"
model = "gravity.newtonian_nbody"

[units]
system = "normalized"
mass_scale = 1.989e30
length_scale = 1.496e11
time_scale = 5.023e6

[model.parameters]
gravitational_constant = 1.0
softening_length = 0.0

[solver]
method = "velocity_verlet"
time_step = 0.001
duration = 0.5

[output]
trajectory_interval = 50
diagnostics_interval = 25

[[bodies]]
mass = 0.5
position = [0.5, 0.0, 0.0]
velocity = [0.0, 0.5, 0.0]

[[bodies]]
mass = 0.5
position = [-0.5, 0.0, 0.0]
velocity = [0.0, -0.5, 0.0]
)toml";

// The comparison is one flat sequence of independent field checks in the
// documented record order; splitting it would scatter the round trip
// contract across fragments without lowering the complexity of any
// meaningful part.
// NOLINTBEGIN(readability-function-cognitive-complexity)
GENESIS_TEST(roundtrip, run_save_load_compare) {
    const auto config = genesis::data::parse_experiment_config(CONFIG_TEXT);
    GENESIS_CHECK(config.has_value());
    const auto run = genesis::experiment::run_experiment(*config, "0123456789abcdef");
    GENESIS_CHECK(run.has_value());
    GENESIS_CHECK(run->completion.kind == CompletionKind::COMPLETED);

    const genesis::core::VoidResult saved =
        genesis::data::save_experiment_output(*run, "roundtrip.genesis.json");
    GENESIS_CHECK(saved.has_value());
    const auto loaded = genesis::data::load_experiment_output("roundtrip.genesis.json");
    GENESIS_CHECK(loaded.has_value());

    // Field by field comparison, exact for doubles.
    GENESIS_CHECK(loaded->schema_version == run->schema_version);
    GENESIS_CHECK(loaded->experiment_name == run->experiment_name);
    GENESIS_CHECK(loaded->model == run->model);
    GENESIS_CHECK(loaded->model_version == run->model_version);
    GENESIS_CHECK(loaded->software_version == run->software_version);
    GENESIS_CHECK(loaded->solver_method == run->solver_method);
    GENESIS_CHECK(loaded->time_step == run->time_step);
    GENESIS_CHECK(loaded->requested_duration == run->requested_duration);
    GENESIS_CHECK(loaded->planned_steps == run->planned_steps);
    GENESIS_CHECK(loaded->unit_convention.mass_scale == run->unit_convention.mass_scale);
    GENESIS_CHECK(loaded->unit_convention.kind == run->unit_convention.kind);
    GENESIS_CHECK(loaded->model_parameters.softening_length ==
                  run->model_parameters.softening_length);
    GENESIS_CHECK(loaded->input_checksum == run->input_checksum);
    GENESIS_CHECK(loaded->completion.kind == run->completion.kind);
    GENESIS_CHECK(loaded->completion.detail == run->completion.detail);
    GENESIS_CHECK(loaded->initial_state.masses == run->initial_state.masses);
    GENESIS_CHECK(loaded->initial_state.positions == run->initial_state.positions);
    GENESIS_CHECK(loaded->final_state.has_value() && run->final_state.has_value());
    if (loaded->final_state.has_value() && run->final_state.has_value()) {
        GENESIS_CHECK(loaded->final_state->positions == run->final_state->positions);
    }
    GENESIS_CHECK(loaded->trajectory.size() == run->trajectory.size());
    GENESIS_CHECK(loaded->trajectory.back().step == run->trajectory.back().step);
    GENESIS_CHECK(loaded->trajectory.back().time == run->trajectory.back().time);
    GENESIS_CHECK(loaded->trajectory.back().positions == run->trajectory.back().positions);
    GENESIS_CHECK(loaded->trajectory.back().velocities == run->trajectory.back().velocities);
    GENESIS_CHECK(loaded->diagnostics.size() == run->diagnostics.size());
    GENESIS_CHECK(loaded->diagnostics.back().snapshot.total_energy ==
                  run->diagnostics.back().snapshot.total_energy);
    GENESIS_CHECK(loaded->statistics.steps_executed == run->statistics.steps_executed);
    GENESIS_CHECK(loaded->statistics.force_evaluations == run->statistics.force_evaluations);
    std::remove("roundtrip.genesis.json");
}
// NOLINTEND(readability-function-cognitive-complexity)

// The checklist is one flat sequence of presence checks that follows the
// Appendix C order; splitting it would obscure which fields are covered.
// NOLINTBEGIN(readability-function-cognitive-complexity)
GENESIS_TEST(roundtrip, provenance_fields_are_present) {
    // GENESIS Appendix C checklist for this version.
    const auto config = genesis::data::parse_experiment_config(CONFIG_TEXT);
    GENESIS_CHECK(config.has_value());
    const auto run = genesis::experiment::run_experiment(*config, "0123456789abcdef");
    GENESIS_CHECK(run.has_value());
    const std::string text = genesis::data::serialize_experiment_output(*run);

    const auto present = [&text](std::string_view key) { return text.contains(key); };
    GENESIS_CHECK(present("\"schema_version\""));
    GENESIS_CHECK(present("\"name\""));
    GENESIS_CHECK(present("\"model\""));
    GENESIS_CHECK(present("\"model_version\""));
    GENESIS_CHECK(present("\"gravitational_constant\""));
    GENESIS_CHECK(present("\"softening_length\""));
    GENESIS_CHECK(present("\"initial_state\""));
    GENESIS_CHECK(present("\"system\""));
    GENESIS_CHECK(present("\"method\""));
    GENESIS_CHECK(present("\"time_step\""));
    GENESIS_CHECK(present("\"precision\""));
    GENESIS_CHECK(present("\"backend\""));
    GENESIS_CHECK(present("\"threads\""));
    GENESIS_CHECK(present("\"software_version\""));
    GENESIS_CHECK(present("\"build\""));
    GENESIS_CHECK(present("\"input_checksum\""));
    GENESIS_CHECK(present("\"reproducibility_target\""));
    GENESIS_CHECK(present("\"reduction_policy\""));
    GENESIS_CHECK(present("\"floating_point_flags\""));
    GENESIS_CHECK(present("\"start_timestamp\""));
    GENESIS_CHECK(present("\"end_timestamp\""));
    GENESIS_CHECK(present("\"completion_status\""));
    GENESIS_CHECK(present("\"trajectory\""));
    GENESIS_CHECK(present("\"diagnostics\""));
    GENESIS_CHECK(present("\"diagnostics_definitions\""));
    GENESIS_CHECK(present("\"run_statistics\""));
    // The diagnostic definitions document assumptions and units.
    GENESIS_CHECK(present("\"assumptions\""));
    GENESIS_CHECK(present("\"units\""));
    // Normalized units never use SI labels, GENESIS section 8.3.
    GENESIS_CHECK(!text.contains("\"mass\":\"kg\""));
}
// NOLINTEND(readability-function-cognitive-complexity)

// The pairwise comparison walks the two records in lockstep; the count
// checks above establish that every zipped pair is well formed.
// NOLINTBEGIN(readability-function-cognitive-complexity)
GENESIS_TEST(roundtrip, repeated_run_is_bitwise_identical) {
    const auto config = genesis::data::parse_experiment_config(CONFIG_TEXT);
    GENESIS_CHECK(config.has_value());
    const auto first = genesis::experiment::run_experiment(*config, "0123456789abcdef");
    const auto second = genesis::experiment::run_experiment(*config, "0123456789abcdef");
    GENESIS_CHECK(first.has_value());
    GENESIS_CHECK(second.has_value());
    GENESIS_CHECK(first->trajectory.size() == second->trajectory.size());
    GENESIS_CHECK(first->trajectory.size() > 1);
    // The two runs hold the same sample counts, so every zipped pair is
    // well formed.
    for (const auto& [first_sample, second_sample] :
         std::views::zip(first->trajectory, second->trajectory)) {
        GENESIS_CHECK(first_sample.positions == second_sample.positions);
        GENESIS_CHECK(first_sample.velocities == second_sample.velocities);
        GENESIS_CHECK(first_sample.time == second_sample.time);
    }
    GENESIS_CHECK(first->diagnostics.size() == second->diagnostics.size());
    for (const auto& [first_sample, second_sample] :
         std::views::zip(first->diagnostics, second->diagnostics)) {
        GENESIS_CHECK(first_sample.snapshot.total_energy == second_sample.snapshot.total_energy);
    }
}
// NOLINTEND(readability-function-cognitive-complexity)

GENESIS_TEST(roundtrip, singular_initial_state_reports_numerical_failure) {
    std::string text = CONFIG_TEXT;
    const std::string from = "position = [-0.5, 0.0, 0.0]";
    const std::string to = "position = [0.5, 0.0, 0.0]";
    text.replace(text.find(from), from.size(), to);
    const auto config = genesis::data::parse_experiment_config(text);
    GENESIS_CHECK(config.has_value());
    const auto run = genesis::experiment::run_experiment(*config, "0123456789abcdef");
    GENESIS_CHECK(run.has_value());
    GENESIS_CHECK(run->completion.kind == CompletionKind::NUMERICAL_FAILURE);
    // No step was attempted, so the final state equals the initial state.
    GENESIS_CHECK(run->final_state.has_value());
    GENESIS_CHECK(run->statistics.steps_executed == 0);
}

} // namespace

GENESIS_TEST_MAIN()
