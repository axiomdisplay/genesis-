// GENESIS unit tests: JSON writer and reader.
//
// The writer and reader are internal components of the data layer; the
// tests exercise them through the public output serialization to avoid
// coupling tests to internals. Round trips must reproduce doubles exactly,
// because the writer uses the shortest round trip representation.

#include "test_framework.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <fstream>
#include <ios>
#include <numbers>
#include <ranges>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"
#include "genesis/core/version.hpp"
#include "genesis/data/checksum.hpp"
#include "genesis/data/config.hpp"
#include "genesis/data/output.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/units/units.hpp"

using genesis::data::CompletionKind;
using genesis::data::CompletionStatus;
using genesis::data::DiagnosticsSample;
using genesis::data::ExperimentOutput;
using genesis::data::RunStatistics;
using genesis::data::TrajectorySample;
using genesis::math::Vec3;
using genesis::physics::gravity::DiagnosticsSnapshot;

namespace {

// Fixture values. The record is a serialization test object, not a
// physical system: the numbers are chosen to stress the text
// representation, which needs a negative double, small exponents, a large
// integer, and values that demand the full seventeen significant digits.
// The mathematical constants stand in for arbitrary doubles and carry no
// geometric meaning here.
constexpr double SAMPLE_G = 6.674e-11;
constexpr double SAMPLE_TIME_STEP = 0.001;
constexpr double SAMPLE_DURATION = 10.0;
constexpr std::uint64_t SAMPLE_STEPS = 10000;
constexpr std::uint64_t SAMPLE_TRAJECTORY_INTERVAL = 10;
constexpr std::uint64_t SAMPLE_DIAGNOSTICS_INTERVAL = 5;
constexpr double SAMPLE_MASS_A = 2.5;
constexpr double SAMPLE_MASS_B = 1e-9;
constexpr double SAMPLE_POSITION_X = -1.5;
constexpr double SAMPLE_POSITION_Z = 3.25;
constexpr double SAMPLE_POSITION_TINY = 1e-300;
constexpr double SAMPLE_VELOCITY_X = 0.25;
constexpr double SAMPLE_VELOCITY_Y = -0.75;
constexpr double SAMPLE_TIME_LATER = 0.01;
constexpr double SAMPLE_POSITION_X_LATER = -1.49;
constexpr double SAMPLE_POSITION_Y_LATER = 0.01;
constexpr double SAMPLE_TOTAL_ENERGY = 0.42331104399774801;
constexpr double SAMPLE_MIN_SEPARATION = 4.5e-8;
constexpr double SAMPLE_MAX_ACCELERATION = 1.2345678901234567e5;
constexpr std::uint64_t SAMPLE_FORCE_EVALUATIONS = 10001;
constexpr std::uint64_t SAMPLE_PAIR_INTERACTIONS = 199980000;
// Nesting depth above the reader's accepted limit of sixteen, so the
// document is rejected before it can allocate for it.
constexpr int DEEP_NESTING_DEPTH = 64;
// A data row holds ten fields, which is nine separators.
constexpr std::size_t CSV_SEPARATOR_COUNT = 9;
// Header row plus two samples with two bodies each.
constexpr std::size_t CSV_ROW_COUNT = 5;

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
    record.build = genesis::data::BuildRecord{"GNU",        "14.2.0",   "Linux", "x86_64",
                                              "Test Model", "0123abcd", "Debug"};
    record.unit_convention = genesis::units::si_convention();
    record.model_parameters = genesis::physics::gravity::GravityParameters{SAMPLE_G, 0.0};
    record.solver_method = genesis::numerical::IntegratorKind::VELOCITY_VERLET;
    record.time_step = SAMPLE_TIME_STEP;
    record.requested_duration = SAMPLE_DURATION;
    record.planned_steps = SAMPLE_STEPS;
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

    record.initial_state.masses = {SAMPLE_MASS_A, SAMPLE_MASS_B};
    record.initial_state.positions = {Vec3{SAMPLE_POSITION_X, 0.0, SAMPLE_POSITION_Z},
                                      Vec3{SAMPLE_POSITION_TINY, 0.5, 0.0}};
    record.initial_state.velocities = {Vec3{0.0, 0.0, 0.0},
                                       Vec3{SAMPLE_VELOCITY_X, SAMPLE_VELOCITY_Y, 1.0}};
    record.final_state = record.initial_state;

    record.trajectory_interval = SAMPLE_TRAJECTORY_INTERVAL;
    record.trajectory.push_back(
        TrajectorySample{0, 0.0, record.initial_state.positions, record.initial_state.velocities});
    record.trajectory.push_back(
        TrajectorySample{SAMPLE_TRAJECTORY_INTERVAL,
                         SAMPLE_TIME_LATER,
                         {Vec3{SAMPLE_POSITION_X_LATER, SAMPLE_POSITION_Y_LATER, SAMPLE_POSITION_Z},
                          Vec3{SAMPLE_POSITION_TINY, 0.5, 0.0}},
                         {Vec3{0.0, 0.0, 0.0}, Vec3{SAMPLE_VELOCITY_X, SAMPLE_VELOCITY_Y, 1.0}}});

    record.diagnostics_interval = SAMPLE_DIAGNOSTICS_INTERVAL;
    DiagnosticsSnapshot snapshot{};
    snapshot.total_mass = SAMPLE_MASS_A + SAMPLE_MASS_B;
    snapshot.total_linear_momentum =
        Vec3{SAMPLE_VELOCITY_X * SAMPLE_MASS_B, SAMPLE_VELOCITY_Y * SAMPLE_MASS_B, SAMPLE_MASS_B};
    snapshot.total_angular_momentum = Vec3{0.0, 0.0, 0.0};
    snapshot.kinetic_energy = std::numbers::pi;
    snapshot.potential_energy = -std::numbers::e;
    snapshot.total_energy = SAMPLE_TOTAL_ENERGY;
    snapshot.min_pairwise_separation = SAMPLE_MIN_SEPARATION;
    snapshot.max_acceleration_magnitude = SAMPLE_MAX_ACCELERATION;
    record.diagnostics.push_back(DiagnosticsSample{0, 0.0, snapshot});

    record.statistics = RunStatistics{SAMPLE_STEPS, SAMPLE_DURATION, 0.5, SAMPLE_FORCE_EVALUATIONS,
                                      SAMPLE_PAIR_INTERACTIONS};
    return record;
}

// The round trip comparison is one flat sequence of independent member
// checks; splitting it would scatter the documented record structure
// across fragments without lowering the measured complexity of any
// meaningful part.
void check_round_trip( // NOLINT(readability-function-cognitive-complexity)
    const ExperimentOutput& original, const ExperimentOutput& loaded) {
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
    // Exact equality: the writer round trips doubles exactly. The two
    // sample lists were checked to hold the same count, so every zipped
    // pair is well formed.
    for (const auto& [loaded_sample, original_sample] :
         std::views::zip(loaded.trajectory, original.trajectory)) {
        GENESIS_CHECK(loaded_sample.step == original_sample.step);
        GENESIS_CHECK(loaded_sample.time == original_sample.time);
        GENESIS_CHECK(loaded_sample.positions == original_sample.positions);
        GENESIS_CHECK(loaded_sample.velocities == original_sample.velocities);
    }
    GENESIS_CHECK(loaded.diagnostics.size() == original.diagnostics.size());
    if (!loaded.diagnostics.empty()) {
        GENESIS_CHECK(loaded.diagnostics.front().snapshot.total_energy ==
                      original.diagnostics.front().snapshot.total_energy);
        GENESIS_CHECK(loaded.diagnostics.front().snapshot.min_pairwise_separation ==
                      original.diagnostics.front().snapshot.min_pairwise_separation);
    }
    GENESIS_CHECK(loaded.statistics.steps_executed == original.statistics.steps_executed);
    GENESIS_CHECK(loaded.statistics.pair_interactions == original.statistics.pair_interactions);
}

GENESIS_TEST(json, serialize_produces_schema_version) {
    const ExperimentOutput record = sample_record();
    const std::string text = genesis::data::serialize_experiment_output(record);
    GENESIS_CHECK(text.contains("\"schema_version\":\"0.1\""));
    GENESIS_CHECK(text.contains("\"input_checksum\":\"0123456789abcdef\""));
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
    GENESIS_CHECK(text.contains(R"(round \"trip\" test)"));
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
    const std::string from = R"("schema_version":"0.1")";
    const std::string to = R"("schema_version":"0.2")";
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
    for (int depth = 0; depth < DEEP_NESTING_DEPTH; ++depth) {
        text += '[';
    }
    text += '1';
    for (int depth = 0; depth < DEEP_NESTING_DEPTH; ++depth) {
        text += ']';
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
    TrajectorySample& last = record.trajectory.back();
    last.positions.push_back(genesis::math::Vec3{2.0, 2.0, 2.0});
    last.velocities.push_back(genesis::math::Vec3{0.5, 0.5, 0.5});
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
    GENESIS_CHECK(record.final_state.has_value());
    if (record.final_state.has_value()) {
        genesis::data::BodyRecords& final_state = *record.final_state;
        final_state.positions.push_back(genesis::math::Vec3{2.0, 2.0, 2.0});
        final_state.velocities.push_back(genesis::math::Vec3{0.5, 0.5, 0.5});
    }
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
    GENESIS_CHECK(csv.contains("step,time,body_index,mass,position_x"));
    // Two samples with two bodies each produce four data rows plus header.
    std::size_t rows = 0;
    std::size_t separator_count = 0;
    for (const char character : csv) {
        if (character == '\n') {
            ++rows;
            if (rows == 1) {
                separator_count = 0;
                continue;
            }
            GENESIS_CHECK(separator_count == CSV_SEPARATOR_COUNT);
            separator_count = 0;
        } else if (character == ',') {
            ++separator_count;
        }
    }
    GENESIS_CHECK(rows == CSV_ROW_COUNT);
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
    GENESIS_CHECK(!first_row.contains("velocity_z"));
}

GENESIS_TEST(json, strict_grammar_violations_are_rejected) {
    // RFC 8259 requires control characters inside strings to be escaped
    // and object member names to be unique; both malformed shapes are
    // rejected instead of being read with silent semantics.
    const std::string control_path = "control.genesis.json";
    {
        std::ofstream file{control_path, std::ios::binary | std::ios::trunc};
        std::string text = R"({"schema_version": "0.")";
        text.push_back('\u0001');
        text += R"("})";
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto control = genesis::data::load_experiment_output(control_path);
    GENESIS_CHECK(!control.has_value());
    std::remove(control_path.c_str());

    const std::string duplicate_path = "duplicate.genesis.json";
    {
        std::ofstream file{duplicate_path, std::ios::binary | std::ios::trunc};
        const std::string text = R"({"schema_version": "0.1", "schema_version": "0.1"})";
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto duplicate = genesis::data::load_experiment_output(duplicate_path);
    GENESIS_CHECK(!duplicate.has_value());
    std::remove(duplicate_path.c_str());
}

GENESIS_TEST(json, incomplete_records_are_rejected) {
    // Every member of the documented format must be present: renaming one
    // of the output only members away must fail the load, because the
    // loader validates the structure of the whole record.
    const ExperimentOutput record = sample_record();
    const std::string complete = genesis::data::serialize_experiment_output(record);
    const auto renamed_load = [&complete](std::string_view from, std::string_view to) {
        std::string text = complete;
        const std::size_t position = text.find(from);
        GENESIS_CHECK(position != std::string::npos);
        text.replace(position, from.size(), to);
        const std::string path = "incomplete.genesis.json";
        {
            std::ofstream file{path, std::ios::binary | std::ios::trunc};
            file.write(text.data(), static_cast<std::streamsize>(text.size()));
        }
        const auto loaded = genesis::data::load_experiment_output(path);
        std::remove(path.c_str());
        return loaded.has_value();
    };
    GENESIS_CHECK(!renamed_load(R"("labels")", R"("lables")"));
    GENESIS_CHECK(!renamed_load(R"("diagnostics_definitions")", R"("diagnostics_definitons")"));
    GENESIS_CHECK(!renamed_load(R"("properties")", R"("propreties")"));
    GENESIS_CHECK(!renamed_load(R"("masses")", R"("mases")"));
}

// A member count wide enough to separate the linear duplicate name check
// from a quadratic scan: one hundred fifty thousand members make the two
// implementations differ by more than the budget below.
constexpr std::size_t WIDE_MEMBER_COUNT = 150000;
// An upper bound on the serialized size of one wide object member with
// its comma; the longest member of the document, "k149999":149999,
// occupies thirteen characters, so sixteen bytes keep the one time
// reserve from reallocating.
constexpr std::size_t WIDE_MEMBER_BYTES = 16;
// The wall clock budget for loading the wide object, in seconds. The
// linear implementation measures well under a tenth of a second in the
// release configuration and under half a second under the sanitizers,
// so the budget exceeds every measured configuration by more than a
// factor of twenty, while the rejected quadratic scan needs tens of
// seconds for the same document.
constexpr double WIDE_LOAD_SECONDS = 10.0;

GENESIS_TEST(json, wide_object_loads_in_bounded_time) {
    // The duplicate member name check runs against a hash set; a linear
    // scan over the accumulated names is quadratic in the member count,
    // and one wide object inside a file at the documented size bound
    // could then consume unbounded processor time, which the untrusted
    // input rules of IC23 11.3 forbid. The document below carries one
    // wide object; it is rejected for its missing documented members,
    // and the load must stay inside the recorded budget.
    std::string text;
    text.reserve(WIDE_MEMBER_COUNT * WIDE_MEMBER_BYTES);
    text += R"({"schema_version":"0.1","pad":{)";
    for (std::size_t index = 0; index < WIDE_MEMBER_COUNT; ++index) {
        if (index > 0) {
            text += ',';
        }
        text += std::format("\"k{}\":{}", index, index);
    }
    text += "}}";
    const std::string wide_path = "wide.genesis.json";
    {
        std::ofstream file{wide_path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto begin = std::chrono::steady_clock::now();
    const auto wide = genesis::data::load_experiment_output(wide_path);
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - begin;
    GENESIS_CHECK(!wide.has_value());
    GENESIS_CHECK(elapsed.count() < WIDE_LOAD_SECONDS);
    std::remove(wide_path.c_str());
}

} // namespace

GENESIS_TEST_MAIN()
