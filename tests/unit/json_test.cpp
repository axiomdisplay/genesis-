// GENESIS unit tests: JSON writer and reader.
//
// The writer and reader are internal components of the data layer; the
// tests exercise them through the public output serialization to avoid
// coupling tests to internals. Round trips must reproduce doubles exactly,
// because the writer uses the shortest round trip representation.

#include "test_framework.hpp"

#include <cstdio>
#include <format>
#include <fstream>
#include <string>

#include "genesis/core/version.hpp"
#include "genesis/data/checksum.hpp"
#include "genesis/data/output.hpp"

using genesis::data::CompletionKind;
using genesis::data::CompletionStatus;
using genesis::data::DiagnosticsSample;
using genesis::data::ExperimentOutput;
using genesis::data::RunStatistics;
using genesis::data::TrajectorySample;
using genesis::math::Vec3;
using genesis::physics::gravity::DiagnosticsSnapshot;
using genesis::units::SystemKind;

namespace {

/// A minimal but complete record with values chosen to stress the text
/// representation: a negative double, a small exponent, and a large
/// integer.
ExperimentOutput sample_record() {
    ExperimentOutput record;
    record.schema_version = std::string{genesis::core::OUTPUT_SCHEMA_VERSION};
    record.experiment_name = "round \"trip\" test";
    record.model = std::string{genesis::core::GRAVITY_MODEL_ID};
    record.model_version = std::string{genesis::core::GRAVITY_MODEL_VERSION};
    record.software_version = std::string{genesis::core::GENESIS_VERSION};
    record.build =
        genesis::data::BuildRecord{"GNU", "14.2.0", "Linux", "x86_64", "0123abcd", "Debug"};
    record.unit_convention = genesis::units::si_convention();
    record.model_parameters = genesis::physics::gravity::GravityParameters{6.674e-11, 0.0};
    record.solver_method = genesis::numerical::IntegratorKind::VELOCITY_VERLET;
    record.time_step = 0.001;
    record.requested_duration = 10.0;
    record.planned_steps = 10000;
    record.output_format = "json";
    record.backend = "cpu";
    record.precision = "float64";
    record.threads = 1;
    record.limits = genesis::data::default_resource_limits();
    record.input_checksum = "0123456789abcdef";
    record.checksum_algorithm = std::string{genesis::data::CHECKSUM_ALGORITHM_ID};
    record.start_timestamp = "2026-12-12T18:00:00Z";
    record.end_timestamp = "2026-12-12T18:00:01Z";
    record.completion =
        CompletionStatus{CompletionKind::COMPLETED, "All planned steps were executed."};

    record.initial_state.masses = {2.5, 1e-9};
    record.initial_state.positions = {Vec3{-1.5, 0.0, 3.25}, Vec3{1e-300, 0.5, 0.0}};
    record.initial_state.velocities = {Vec3{0.0, 0.0, 0.0}, Vec3{0.25, -0.75, 1.0}};
    record.final_state = record.initial_state;

    record.trajectory_interval = 10;
    record.trajectory.push_back(
        TrajectorySample{0, 0.0, record.initial_state.positions, record.initial_state.velocities});
    record.trajectory.push_back(TrajectorySample{10,
                                                 0.01,
                                                 {Vec3{-1.49, 0.01, 3.25}, Vec3{1e-300, 0.5, 0.0}},
                                                 {Vec3{0.0, 0.0, 0.0}, Vec3{0.25, -0.75, 1.0}}});

    record.diagnostics_interval = 5;
    DiagnosticsSnapshot snapshot{};
    snapshot.total_mass = 2.5 + 1e-9;
    snapshot.total_linear_momentum = Vec3{0.25e-9, -0.75e-9, 1e-9};
    snapshot.total_angular_momentum = Vec3{0.0, 0.0, 0.0};
    snapshot.kinetic_energy = 3.141592653589793;
    snapshot.potential_energy = -2.718281828459045;
    snapshot.total_energy = 0.42331104399774801;
    snapshot.min_pairwise_separation = 4.5e-8;
    snapshot.max_acceleration_magnitude = 1.2345678901234567e5;
    record.diagnostics.push_back(DiagnosticsSample{0, 0.0, snapshot});

    record.statistics = RunStatistics{10000, 10.0, 0.5, 10001, 199980000};
    return record;
}

void check_round_trip(const ExperimentOutput& original, const ExperimentOutput& loaded) {
    GENESIS_CHECK(loaded.schema_version == original.schema_version);
    GENESIS_CHECK(loaded.experiment_name == original.experiment_name);
    GENESIS_CHECK(loaded.model == original.model);
    GENESIS_CHECK(loaded.build.compiler == original.build.compiler);
    GENESIS_CHECK(loaded.build.git_commit == original.build.git_commit);
    GENESIS_CHECK(loaded.time_step == original.time_step);
    GENESIS_CHECK(loaded.planned_steps == original.planned_steps);
    GENESIS_CHECK(loaded.completion.kind == original.completion.kind);
    GENESIS_CHECK(loaded.reproducibility_target == original.reproducibility_target);
    GENESIS_CHECK(loaded.reduction_policy == original.reduction_policy);
    GENESIS_CHECK(loaded.floating_point_flags == original.floating_point_flags);
    GENESIS_CHECK(loaded.completion.detail == original.completion.detail);
    GENESIS_CHECK(loaded.limits.max_bodies == original.limits.max_bodies);
    GENESIS_CHECK(loaded.input_checksum == original.input_checksum);
    GENESIS_CHECK(loaded.initial_state.masses == original.initial_state.masses);
    GENESIS_CHECK(loaded.initial_state.positions == original.initial_state.positions);
    GENESIS_CHECK(loaded.initial_state.velocities == original.initial_state.velocities);
    GENESIS_CHECK(loaded.trajectory.size() == original.trajectory.size());
    for (std::size_t index = 0; index < original.trajectory.size(); ++index) {
        GENESIS_CHECK(loaded.trajectory[index].step == original.trajectory[index].step);
        // Exact equality: the writer round trips doubles exactly.
        GENESIS_CHECK(loaded.trajectory[index].time == original.trajectory[index].time);
        GENESIS_CHECK(loaded.trajectory[index].positions == original.trajectory[index].positions);
        GENESIS_CHECK(loaded.trajectory[index].velocities == original.trajectory[index].velocities);
    }
    GENESIS_CHECK(loaded.diagnostics.size() == original.diagnostics.size());
    GENESIS_CHECK(loaded.diagnostics[0].snapshot.total_energy ==
                  original.diagnostics[0].snapshot.total_energy);
    GENESIS_CHECK(loaded.diagnostics[0].snapshot.min_pairwise_separation ==
                  original.diagnostics[0].snapshot.min_pairwise_separation);
    GENESIS_CHECK(loaded.statistics.steps_executed == original.statistics.steps_executed);
    GENESIS_CHECK(loaded.statistics.pair_interactions == original.statistics.pair_interactions);
}

GENESIS_TEST(json, serialize_produces_schema_version) {
    const ExperimentOutput record = sample_record();
    const std::string text = genesis::data::serialize_experiment_output(record);
    GENESIS_CHECK(text.find("\"schema_version\":\"0.1\"") != std::string::npos);
    GENESIS_CHECK(text.find("\"input_checksum\":\"0123456789abcdef\"") != std::string::npos);
}

GENESIS_TEST(json, save_load_round_trip_is_exact) {
    const ExperimentOutput record = sample_record();
    const std::string path = "roundtrip.genesis.json";
    const auto saved = genesis::data::save_experiment_output(record, path);
    GENESIS_CHECK(saved.has_value());
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(loaded.has_value());
    if (loaded.has_value()) {
        check_round_trip(record, *loaded);
    }
    std::remove(path.c_str());
}

GENESIS_TEST(json, escaped_strings_round_trip) {
    const ExperimentOutput record = sample_record();
    const std::string text = genesis::data::serialize_experiment_output(record);
    GENESIS_CHECK(text.find("round \\\"trip\\\" test") != std::string::npos);
}

GENESIS_TEST(json, malformed_documents_are_rejected) {
    // The reader is exercised through the public loader; the writer output
    // is corrupted before each read.
    const ExperimentOutput record = sample_record();
    std::string text = genesis::data::serialize_experiment_output(record);
    // Remove the final closing brace.
    text.pop_back();
    const std::string temporary = "corrupted.genesis.json";
    {
        std::ofstream file{temporary, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(temporary);
    GENESIS_CHECK(!loaded.has_value());
    GENESIS_CHECK(loaded.error().code == genesis::core::ErrorCode::STORAGE_FAILURE);
    std::remove(temporary.c_str());

    // A document with content after the end is also rejected.
    std::string trailing = genesis::data::serialize_experiment_output(record);
    trailing += " {}";
    const std::string trailing_path = "trailing.genesis.json";
    {
        std::ofstream file{trailing_path, std::ios::binary | std::ios::trunc};
        file.write(trailing.data(), static_cast<std::streamsize>(trailing.size()));
    }
    const auto trailing_loaded = genesis::data::load_experiment_output(trailing_path);
    GENESIS_CHECK(!trailing_loaded.has_value());
    std::remove(trailing_path.c_str());
}

GENESIS_TEST(json, unsupported_schema_version_is_rejected) {
    const ExperimentOutput record = sample_record();
    std::string text = genesis::data::serialize_experiment_output(record);
    const std::string from = "\"schema_version\":\"0.1\"";
    const std::string to = "\"schema_version\":\"0.2\"";
    const std::size_t position = text.find(from);
    GENESIS_CHECK(position != std::string::npos);
    text.replace(position, from.size(), to);
    const std::string path = "future_schema.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    GENESIS_CHECK(loaded.error().code == genesis::core::ErrorCode::UNSUPPORTED_SCHEMA);
    std::remove(path.c_str());
}

GENESIS_TEST(json, booleans_and_null_are_rejected) {
    const std::string path = "boolean.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        const std::string text = "{\"schema_version\": true}";
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    std::remove(path.c_str());
}

GENESIS_TEST(json, deep_nesting_is_rejected) {
    // A document nested beyond the accepted depth limit is rejected before
    // it can consume unbounded memory.
    std::string text;
    for (int depth = 0; depth < 64; ++depth) {
        text += "[";
    }
    text += "1";
    for (int depth = 0; depth < 64; ++depth) {
        text += "]";
    }
    const std::string path = "deep.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    std::remove(path.c_str());
}

GENESIS_TEST(json, trajectory_body_count_mismatch_is_rejected) {
    // A record whose trajectory samples hold a different body count than
    // the initial state must be rejected: the CSV export indexes masses by
    // the sample body index, so a mismatch would read out of bounds.
    ExperimentOutput record = sample_record();
    record.trajectory.back().positions.push_back(genesis::math::Vec3{2.0, 2.0, 2.0});
    record.trajectory.back().velocities.push_back(genesis::math::Vec3{0.5, 0.5, 0.5});
    const std::string text = genesis::data::serialize_experiment_output(record);
    const std::string path = "mismatched.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    GENESIS_CHECK(loaded.error().code == genesis::core::ErrorCode::STORAGE_FAILURE);
    std::remove(path.c_str());
}

GENESIS_TEST(json, final_state_body_count_mismatch_is_rejected) {
    ExperimentOutput record = sample_record();
    record.final_state->positions.push_back(genesis::math::Vec3{2.0, 2.0, 2.0});
    record.final_state->velocities.push_back(genesis::math::Vec3{0.5, 0.5, 0.5});
    const std::string text = genesis::data::serialize_experiment_output(record);
    const std::string path = "mismatched_final.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    std::remove(path.c_str());
}

GENESIS_TEST(json, non_integral_counts_are_rejected) {
    const ExperimentOutput record = sample_record();
    std::string text = genesis::data::serialize_experiment_output(record);
    const std::string from = "\"steps_executed\":10000";
    const std::size_t position = text.find(from);
    GENESIS_CHECK(position != std::string::npos);
    text.replace(position, from.size(), "\"steps_executed\":10000.5");
    const std::string path = "fractional.genesis.json";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto loaded = genesis::data::load_experiment_output(path);
    GENESIS_CHECK(!loaded.has_value());
    std::remove(path.c_str());
}

GENESIS_TEST(json, csv_export_columns_and_rows) {
    const ExperimentOutput record = sample_record();
    const std::string csv = genesis::data::export_trajectory_csv(record);
    GENESIS_CHECK(csv.find("step,time,body_index,mass,position_x") != std::string::npos);
    // Two samples with two bodies each produce four data rows plus header.
    // Every data row holds ten fields, which is nine separators.
    std::size_t rows = 0;
    std::size_t separator_count = 0;
    for (const char character : csv) {
        if (character == '\n') {
            ++rows;
            if (rows == 1) {
                separator_count = 0;
                continue;
            }
            GENESIS_CHECK(separator_count == 9);
            separator_count = 0;
        } else if (character == ',') {
            ++separator_count;
        }
    }
    GENESIS_CHECK(rows == 5);
}

GENESIS_TEST(json, csv_export_writes_all_ten_columns) {
    // The velocity_z column was once silently lost by a short format
    // string; this case guards the tenth field of the first data row.
    const ExperimentOutput record = sample_record();
    const std::string csv = genesis::data::export_trajectory_csv(record);
    const std::size_t first_line_end = csv.find('\n');
    const std::size_t second_line_end = csv.find('\n', first_line_end + 1);
    GENESIS_CHECK(first_line_end != std::string::npos);
    GENESIS_CHECK(second_line_end != std::string::npos);
    const std::string first_row =
        csv.substr(first_line_end + 1, second_line_end - first_line_end - 1);
    const std::size_t last_comma = first_row.rfind(',');
    GENESIS_CHECK(last_comma != std::string::npos);
    GENESIS_CHECK(first_row.size() - last_comma - 1 > 0);
    GENESIS_CHECK(first_row.find("velocity_z") == std::string::npos);
}

} // namespace

GENESIS_TEST_MAIN()
