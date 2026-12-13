// GENESIS command line interface.
//
// Commands implemented and documented in this version:
//   genesis --version
//   genesis validate <config.toml>
//   genesis run <config.toml> [--output <path>] [--log-level <level>]
//   genesis inspect <result.json>
//   genesis export <result.json> --format csv [--output <path>]
//   genesis benchmark gravity
//
// Exit codes are documented in docs/user-guide/build-and-usage.md:
//   0 success, 1 internal error, 2 invalid configuration or input,
//   3 unsupported schema, 4 numerical failure, 5 storage failure,
//   6 resource limit exceeded.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <numbers>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/core/log.hpp"
#include "genesis/core/version.hpp"
#include "genesis/data/checksum.hpp"
#include "genesis/data/config.hpp"
#include "genesis/data/output.hpp"
#include "genesis/experiment/runner.hpp"
#include "genesis/math/tolerance.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"

namespace {

namespace fs = std::filesystem;
namespace core = genesis::core;
namespace data = genesis::data;
namespace experiment = genesis::experiment;
namespace numerical = genesis::numerical;
namespace physics = genesis::physics;
namespace units = genesis::units;

// The exit codes of the documented command contract come from the shared
// constants of the core error module, so the command layer and the error
// mapping cannot drift apart.

void print_usage() {
    std::println("Usage:");
    std::println("  genesis --version");
    std::println("  genesis validate <config.toml>");
    std::println("  genesis run <config.toml> [--output <path>] [--log-level <level>]");
    std::println("  genesis inspect <result.json>");
    std::println("  genesis export <result.json> --format csv [--output <path>]");
    std::println("  genesis benchmark gravity");
    std::println("Log levels: error, warn, info, debug, trace.");
}

[[nodiscard]] core::Result<std::string> read_text_file(const std::string& path) {
    std::error_code size_error;
    const std::uintmax_t size = fs::file_size(path, size_error);
    if (size_error) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The file '{}' cannot be accessed.", path)));
    }
    if (size > genesis::data::MAX_CONFIG_FILE_BYTES) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The file '{}' holds {} bytes, above the accepted limit of {} "
                        "bytes.",
                        path, static_cast<std::uint64_t>(size),
                        genesis::data::MAX_CONFIG_FILE_BYTES)));
    }
    std::ifstream file{path, std::ios::binary};
    if (!file.is_open()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The file '{}' cannot be opened for reading.", path)));
    }
    std::string text(size, '\0');
    if (size > 0) {
        file.read(text.data(), static_cast<std::streamsize>(size));
        if (file.gcount() != static_cast<std::streamsize>(size)) {
            return std::unexpected(
                core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                 std::format("The file '{}' could not be read completely.", path)));
        }
    }
    return text;
}

// Benchmark configuration of ADR-015: one hundred fixed steps at a step
// size of one thousandth, sampled every fifty steps.
constexpr double BENCHMARK_TIME_STEP = 0.001;
constexpr double BENCHMARK_DURATION = 0.1;
constexpr std::uint64_t BENCHMARK_INTERVAL = 50;
constexpr std::uint64_t BENCHMARK_STEPS = 100;
// The published figure eight initial conditions of Chenciner and Montgomery
// (2000), cited in examples/gravity/three_body_figure_eight.toml.
constexpr double FIGURE_EIGHT_POSITION_X = 0.97000436;
constexpr double FIGURE_EIGHT_POSITION_Y = 0.24308753;
constexpr double FIGURE_EIGHT_VELOCITY_X = 0.4662036850;
constexpr double FIGURE_EIGHT_VELOCITY_Y = 0.4323657300;
constexpr double FIGURE_EIGHT_CENTER_VELOCITY_X = 0.93240737;
constexpr double FIGURE_EIGHT_CENTER_VELOCITY_Y = 0.86473146;
// The ring cases place bodies on a circle with a height perturbation whose
// amplitude keeps every pairwise separation nonzero over the benchmark
// interval; the harmonic triple spacing breaks planar symmetry.
constexpr double RING_HEIGHT_AMPLITUDE = 0.1;
constexpr double RING_HEIGHT_HARMONIC = 3.0;

/// Reports the exception of the command boundary without letting another
/// one escape. The empty catch is deliberate: reporting the failure of
/// the failure reporter cannot succeed, and rethrowing would terminate the
/// process during shutdown reporting.
void report_unexpected_failure(const std::exception* exception) noexcept {
    try {
        if (exception != nullptr) {
            std::println(stderr, "error: An unexpected failure occurred: {}", exception->what());
        } else {
            std::println(stderr, "error: An unexpected failure occurred.");
        }
    } catch (...) { // NOLINT(bugprone-empty-catch)
        // No further reporting path exists.
    }
}

[[nodiscard]] int report_error(const core::Error& error) {
    core::log::error("cli", error.message);
    std::println(stderr, "error: {}", error.message);
    return core::exit_code_for(error.code);
}

[[nodiscard]] int command_version() {
    std::println("genesis {}", core::GENESIS_VERSION);
    return core::EXIT_SUCCESS_CODE;
}

/// One loaded configuration together with its file checksum.
struct LoadedConfig {
    data::ExperimentConfig config;
    std::string checksum_hex;
};

[[nodiscard]] core::Result<LoadedConfig> load_config(const std::string& path) {
    const core::Result<std::string> text = read_text_file(path);
    if (!text.has_value()) {
        return std::unexpected(text.error());
    }
    core::Result<data::ExperimentConfig> parsed = data::parse_experiment_config(*text);
    if (!parsed.has_value()) {
        return std::unexpected(parsed.error());
    }
    return LoadedConfig{std::move(*parsed), data::format_checksum(data::fnv1a64_text(*text))};
}

[[nodiscard]] int command_validate(const std::string& path) {
    const core::Result<LoadedConfig> loaded = load_config(path);
    if (!loaded.has_value()) {
        return report_error(loaded.error());
    }
    const data::ExperimentConfig& config = loaded->config;
    const numerical::IntegratorProperties properties =
        numerical::integrator_properties(config.solver_method);
    std::println("Configuration '{}' is valid.", path);
    std::println("  experiment: {}", config.experiment_name);
    std::println("  model: {}", config.model);
    std::println("  bodies: {}", config.bodies.size());
    std::println("  integrator: {} (order {})", properties.name, properties.order);
    std::println("  time step: {}", config.time_step);
    std::println("  duration: {}", config.duration);
    std::println("  planned steps: {}", config.planned_steps);
    std::println("  planned samples: {}", config.planned_samples);
    std::println("  units: {}",
                 config.unit_convention.kind == units::SystemKind::SI ? "si" : "normalized");
    std::println("  input checksum: {} ({})", loaded->checksum_hex, data::CHECKSUM_ALGORITHM_ID);
    return core::EXIT_SUCCESS_CODE;
}

[[nodiscard]] std::string default_output_path(const data::ExperimentConfig& config) {
    return std::format("{}.genesis.json", config.experiment_name);
}

[[nodiscard]] int command_run(const data::ExperimentConfig& config, const std::string& checksum_hex,
                              const std::string& output_path) {
    const core::Result<data::ExperimentOutput> run =
        experiment::run_experiment(config, checksum_hex);
    if (!run.has_value()) {
        return report_error(run.error());
    }
    const core::VoidResult saved = data::save_experiment_output(*run, output_path);
    if (!saved.has_value()) {
        return report_error(saved.error());
    }
    std::println("Experiment '{}' finished with status {}.", run->experiment_name,
                 data::completion_status_id(run->completion.kind));
    std::println("  steps executed: {}", run->statistics.steps_executed);
    std::println("  end time: {}", run->statistics.end_time);
    std::println("  wall clock: {} s", run->statistics.wall_clock_seconds);
    if (!run->diagnostics.empty()) {
        const std::string energy_unit{units::energy_label(run->unit_convention.kind)};
        const auto& final_diagnostic = run->diagnostics.back();
        std::println("  final total energy: {} {}", final_diagnostic.snapshot.total_energy,
                     energy_unit);
        std::println("  final kinetic energy: {} {}", final_diagnostic.snapshot.kinetic_energy,
                     energy_unit);
        std::println("  final potential energy: {} {}", final_diagnostic.snapshot.potential_energy,
                     energy_unit);
    }
    std::println("  output: {}", output_path);
    switch (run->completion.kind) {
    case data::CompletionKind::COMPLETED:
        return core::EXIT_SUCCESS_CODE;
    case data::CompletionKind::NUMERICAL_FAILURE:
        std::println(stderr, "error: {}", run->completion.detail);
        return core::EXIT_NUMERICAL_FAILURE_CODE;
    case data::CompletionKind::RESOURCE_LIMIT_REACHED:
        std::println(stderr, "error: {}", run->completion.detail);
        return core::EXIT_RESOURCE_LIMIT_CODE;
    }
    return core::EXIT_INTERNAL_ERROR_CODE;
}

[[nodiscard]] int command_inspect(const std::string& path) {
    const core::Result<data::ExperimentOutput> record = data::load_experiment_output(path);
    if (!record.has_value()) {
        return report_error(record.error());
    }
    const units::SystemKind kind = record->unit_convention.kind;
    std::println("Experiment '{}'", record->experiment_name);
    std::println("  model: {} (version {})", record->model, record->model_version);
    std::println("  software: genesis {} ({})", record->software_version, record->build.git_commit);
    std::println("  completion: {} ({})", data::completion_status_id(record->completion.kind),
                 record->completion.detail);
    std::println("  steps executed: {}", record->statistics.steps_executed);
    std::println("  end time: {} {}", record->statistics.end_time, units::time_label(kind));
    std::println("  integrator: {}", numerical::integrator_name(record->solver_method));
    std::println("  unit system: {}", kind == units::SystemKind::SI ? "si" : "normalized");
    std::println("  input checksum: {} ({})", record->input_checksum, record->checksum_algorithm);
    std::println("  trajectory samples: {}", record->trajectory.size());
    std::println("  diagnostics samples: {}", record->diagnostics.size());
    if (!record->diagnostics.empty()) {
        const auto& last = record->diagnostics.back();
        std::println("  final diagnostics at step {}:", last.step);
        std::println("    total mass: {} {}", last.snapshot.total_mass, units::mass_label(kind));
        std::println("    total energy: {} {}", last.snapshot.total_energy,
                     units::energy_label(kind));
        if (last.snapshot.min_pairwise_separation.has_value()) {
            std::println("    minimum pairwise separation: {} {}",
                         *last.snapshot.min_pairwise_separation, units::length_label(kind));
        }
        std::println("    maximum acceleration: {} {}", last.snapshot.max_acceleration_magnitude,
                     units::acceleration_label(kind));
    }
    return core::EXIT_SUCCESS_CODE;
}

// Local exception from bugprone-easily-swapped-parameters: the parameter
// pair follows the documented command order: the input
// record path, then the output path. The call sites are fixed and the
// usage text documents the order.
[[nodiscard]] int
command_export(const std::string& path, // NOLINT(bugprone-easily-swappable-parameters)
               const std::string& output_path) {
    const core::Result<data::ExperimentOutput> record = data::load_experiment_output(path);
    if (!record.has_value()) {
        return report_error(record.error());
    }
    const std::string csv = data::export_trajectory_csv(*record);
    // The temporary path carries a timestamp so that concurrent exports to
    // the same output path do not share a temporary file, mirroring the
    // record writer.
    const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string temporary_path = std::format("{}.tmp{}", output_path, tick);
    {
        std::ofstream file{temporary_path, std::ios::binary | std::ios::trunc};
        if (!file.is_open()) {
            return report_error(
                core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                 std::format("The file '{}' cannot be created.", temporary_path)));
        }
        file.write(csv.data(), static_cast<std::streamsize>(csv.size()));
        file.flush();
        if (!file.good()) {
            std::error_code remove_error;
            fs::remove(temporary_path, remove_error);
            return report_error(core::make_error(
                core::ErrorCode::STORAGE_FAILURE,
                std::format("The file '{}' could not be written.", temporary_path)));
        }
    }
    std::error_code rename_error;
    fs::rename(temporary_path, output_path, rename_error);
    if (rename_error) {
        std::error_code remove_error;
        fs::remove(temporary_path, remove_error);
        return report_error(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The completed export could not be moved to '{}': {}.",
                                         output_path, rename_error.message())));
    }
    std::println("Trajectory written to '{}'.", output_path);
    return core::EXIT_SUCCESS_CODE;
}

[[nodiscard]] data::ExperimentConfig benchmark_config(std::vector<physics::gravity::Body> bodies,
                                                      std::string name) {
    data::ExperimentConfig config{};
    config.schema_version = std::string{genesis::core::CONFIG_SCHEMA_VERSION};
    config.experiment_name = std::move(name);
    config.model = std::string{genesis::core::GRAVITY_MODEL_ID};
    config.unit_convention = genesis::units::si_convention();
    config.model_parameters = physics::gravity::GravityParameters{1.0, 0.0};
    config.solver_method = numerical::IntegratorKind::VELOCITY_VERLET;
    config.time_step = BENCHMARK_TIME_STEP;
    config.duration = BENCHMARK_DURATION;
    config.trajectory_interval = BENCHMARK_INTERVAL;
    config.diagnostics_interval = BENCHMARK_INTERVAL;
    config.output_format = "json";
    config.backend = "cpu";
    config.precision = "float64";
    config.threads = 1;
    config.limits = data::default_resource_limits();
    config.bodies = std::move(bodies);
    config.planned_steps = BENCHMARK_STEPS;
    config.planned_samples = data::sample_count(BENCHMARK_STEPS, BENCHMARK_INTERVAL);
    return config;
}

/// Deterministic initial states for the benchmark sizes. Two bodies use the
/// circular reference pair, three bodies use the figure eight initial
/// conditions published by Chenciner and Montgomery (2000) and cited in
/// examples/gravity/three_body_figure_eight.toml, and larger sizes place
/// bodies on a slightly non planar ring; the ring height perturbation
/// amplitude 0.1 keeps every pairwise separation nonzero during the short
/// benchmark interval.
[[nodiscard]] std::vector<physics::gravity::Body> benchmark_bodies(std::size_t count) {
    using genesis::math::Vec3;
    std::vector<physics::gravity::Body> bodies;
    bodies.reserve(count);
    if (count == 2) {
        bodies.push_back(physics::gravity::Body{0.5, Vec3{0.5, 0.0, 0.0}, Vec3{0.0, 0.5, 0.0}});
        bodies.push_back(physics::gravity::Body{0.5, Vec3{-0.5, 0.0, 0.0}, Vec3{0.0, -0.5, 0.0}});
        return bodies;
    }
    if (count == 3) {
        bodies.push_back(physics::gravity::Body{
            1.0, Vec3{-FIGURE_EIGHT_POSITION_X, FIGURE_EIGHT_POSITION_Y, 0.0},
            Vec3{FIGURE_EIGHT_VELOCITY_X, FIGURE_EIGHT_VELOCITY_Y, 0.0}});
        bodies.push_back(physics::gravity::Body{
            1.0, Vec3{FIGURE_EIGHT_POSITION_X, -FIGURE_EIGHT_POSITION_Y, 0.0},
            Vec3{FIGURE_EIGHT_VELOCITY_X, FIGURE_EIGHT_VELOCITY_Y, 0.0}});
        bodies.push_back(physics::gravity::Body{
            1.0, Vec3{0.0, 0.0, 0.0},
            Vec3{-FIGURE_EIGHT_CENTER_VELOCITY_X, -FIGURE_EIGHT_CENTER_VELOCITY_Y, 0.0}});
        return bodies;
    }
    for (std::size_t index = 0; index < count; ++index) {
        const double angle =
            (2.0 * std::numbers::pi * static_cast<double>(index)) / static_cast<double>(count);
        bodies.push_back(physics::gravity::Body{
            1.0,
            Vec3{std::cos(angle), std::sin(angle),
                 RING_HEIGHT_AMPLITUDE * std::sin(RING_HEIGHT_HARMONIC * angle)},
            Vec3{0.0, 0.0, 0.0}});
    }
    return bodies;
}

/// One measured repetition of a benchmark case.
struct BenchmarkRun {
    double wall_clock_seconds{0.0};
    double cpu_seconds{0.0};
    /// Relative change of the total energy over the case, against the
    /// initial total energy as the reference.
    double energy_drift{0.0};
    std::uint64_t force_evaluations{0};
    std::uint64_t pair_interactions{0};
    std::uint64_t steps_executed{0};
};

/// Runs one benchmark case once and measures it. The wall clock and the
/// process CPU time both wrap the complete run of the case, so the two
/// measure the same scope.
[[nodiscard]] core::Result<BenchmarkRun> run_benchmark_case(const data::ExperimentConfig& config) {
    const auto wall_begin = std::chrono::steady_clock::now();
    const std::clock_t cpu_begin = std::clock();
    const core::Result<data::ExperimentOutput> run =
        experiment::run_experiment(config, "benchmark");
    const std::clock_t cpu_end = std::clock();
    const auto wall_end = std::chrono::steady_clock::now();
    if (!run.has_value()) {
        return std::unexpected(run.error());
    }
    if (run->completion.kind != data::CompletionKind::COMPLETED) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INTERNAL_ERROR,
                             std::format("The benchmark case with {} bodies did not "
                                         "complete: {}.",
                                         config.bodies.size(), run->completion.detail)));
    }
    BenchmarkRun measured{};
    measured.wall_clock_seconds = std::chrono::duration<double>(wall_end - wall_begin).count();
    measured.cpu_seconds = static_cast<double>(cpu_end - cpu_begin) / CLOCKS_PER_SEC;
    measured.force_evaluations = run->statistics.force_evaluations;
    measured.pair_interactions = run->statistics.pair_interactions;
    measured.steps_executed = run->statistics.steps_executed;
    // Correctness comparison of GENESIS.md section 21.1: the relative
    // drift of the total energy over the case. The cases are
    // deterministic, so every repetition reports the same value.
    if (!run->diagnostics.empty()) {
        measured.energy_drift =
            genesis::math::relative_error(run->diagnostics.back().snapshot.total_energy,
                                          run->diagnostics.front().snapshot.total_energy);
    }
    return measured;
}

[[nodiscard]] int command_benchmark() {
    // Benchmark cases of GENESIS.md section 21.2 that stay small enough for
    // an ordinary machine; the 1,000 and 10,000 body cases of that section
    // remain available through a configuration with raised limits.
    constexpr std::array BENCHMARK_SIZES = {std::size_t{2}, std::size_t{3}, std::size_t{10},
                                            std::size_t{100}};
    // Repetition policy of GENESIS.md section 21.1: one warm up run per
    // case is discarded, then the median and the minimum of the measured
    // repetitions are reported.
    constexpr std::size_t BENCHMARK_WARM_UP_RUNS = 1;
    constexpr std::size_t BENCHMARK_REPETITIONS = 5;
    const core::BuildInfo build = core::current_build_info();
    std::println("genesis gravity benchmark, software {} ({})", core::GENESIS_VERSION,
                 build.git_commit);
    // The identity lines make every printout self contained, as required by
    // GENESIS.md section 21.1 for a performance claim.
    std::println("compiler {} {}, build {}, operating system {}, target {}", build.compiler,
                 build.compiler_version, build.build_type, build.operating_system,
                 build.target_processor);
    std::println("executing processor {}", core::cpu_model());
    std::println("backend cpu, threads 1, precision float64, integrator velocity_verlet, "
                 "time step 0.001, 100 steps per case.");
    std::println("warm-up runs discarded per case: {}, repetitions per case: {}.",
                 BENCHMARK_WARM_UP_RUNS, BENCHMARK_REPETITIONS);
    std::println("timing: wall clock of std::chrono::steady_clock and process CPU time of "
                 "std::clock, both around the complete run of a case.");
    std::println("summary: median and minimum wall clock of the repetitions; the energy "
                 "drift column compares the final with the initial total energy.");
    std::println("The load of this machine during the measurement is recorded by the "
                 "operator alongside the numbers.");
    std::println("{:>7} {:>12} {:>12} {:>12} {:>12} {:>12} {:>12} {:>11} {:>14} {:>14}", "bodies",
                 "median wall s", "min wall s", "cpu s", "step s", "steps per s", "bodies per s",
                 "energy drift", "force evals", "pair inter");
    for (const std::size_t size : BENCHMARK_SIZES) {
        const data::ExperimentConfig config =
            benchmark_config(benchmark_bodies(size), std::format("benchmark_{}", size));
        // The warm up run is discarded entirely.
        for (std::size_t index = 0; index < BENCHMARK_WARM_UP_RUNS; ++index) {
            const core::Result<BenchmarkRun> warm_up = run_benchmark_case(config);
            if (!warm_up.has_value()) {
                return report_error(warm_up.error());
            }
        }
        std::vector<double> wall_seconds;
        std::vector<double> cpu_seconds;
        wall_seconds.reserve(BENCHMARK_REPETITIONS);
        cpu_seconds.reserve(BENCHMARK_REPETITIONS);
        BenchmarkRun reference_run{};
        for (std::size_t index = 0; index < BENCHMARK_REPETITIONS; ++index) {
            const core::Result<BenchmarkRun> measured = run_benchmark_case(config);
            if (!measured.has_value()) {
                return report_error(measured.error());
            }
            wall_seconds.push_back(measured->wall_clock_seconds);
            cpu_seconds.push_back(measured->cpu_seconds);
            reference_run = *measured;
        }
        std::sort(wall_seconds.begin(), wall_seconds.end());
        std::sort(cpu_seconds.begin(), cpu_seconds.end());
        // Both lists hold exactly the repetition count entries, so the
        // middle index of the sorted list is in range.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        const double median_wall = wall_seconds[wall_seconds.size() / 2];
        const double minimum_wall = wall_seconds.front();
        const double median_cpu = cpu_seconds[cpu_seconds.size() / 2];
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        const double step_seconds = median_wall / static_cast<double>(reference_run.steps_executed);
        const double steps_per_second =
            median_wall > 0.0 ? static_cast<double>(reference_run.steps_executed) / median_wall
                              : 0.0;
        const double bodies_per_second = steps_per_second * static_cast<double>(size);
        const std::string energy_drift = std::isfinite(reference_run.energy_drift)
                                             ? std::format("{:.2e}", reference_run.energy_drift)
                                             : std::string("n/a");
        std::println(
            "{:>7} {:>12.6} {:>12.6} {:>12.6} {:>12.6} {:>12.0f} {:>12.0f} {:>11} {:>14} {:>14}",
            size, median_wall, minimum_wall, median_cpu, step_seconds, steps_per_second,
            bodies_per_second, energy_drift, reference_run.force_evaluations,
            reference_run.pair_interactions);
    }
    return core::EXIT_SUCCESS_CODE;
}

/// Reads one command argument by position. Every caller checks the
/// argument count before the call: the command branches test the size, and
/// the option loops test the upper bound. The argument span is fixed by the
/// operating system at process start, so it cannot change size.
[[nodiscard]] std::string_view argument_at(std::span<const char* const> arguments,
                                           std::size_t index) noexcept {
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return arguments[index];
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
}

// The command dispatch maps the documented usage text to one handler per
// command; its measured complexity reflects the documented command set.
[[nodiscard]] int dispatch( // NOLINT(readability-function-cognitive-complexity)
    std::span<const char* const> arguments) {
    if (arguments.empty()) {
        print_usage();
        return core::EXIT_INVALID_INPUT_CODE;
    }
    // The empty check above bounds the first argument read.
    const std::string_view command = argument_at(arguments, 0);
    // The version query takes no further argument; an extra one is an
    // unknown command line, like every other arity violation.
    if (command == "--version" && arguments.size() == 1) {
        return command_version();
    }
    if (command == "validate" && arguments.size() == 2) {
        return command_validate(std::string{argument_at(arguments, 1)});
    }
    if (command == "run" && arguments.size() >= 2) {
        // The options track presence, so an explicitly empty value is an
        // error instead of an absent flag: a requested value is never
        // silently replaced by its default.
        std::optional<std::string> output_path;
        std::optional<std::string_view> log_level;
        for (std::size_t index = 2; index < arguments.size(); index += 2) {
            // The loop condition bounds the option read, and the size guard
            // bounds the value read; argument_at carries the invariant.
            const std::string_view option = argument_at(arguments, index);
            if (option == "--output" && index + 1 < arguments.size()) {
                output_path = std::string{argument_at(arguments, index + 1)};
            } else if (option == "--log-level" && index + 1 < arguments.size()) {
                log_level = argument_at(arguments, index + 1);
            } else {
                print_usage();
                return core::EXIT_INVALID_INPUT_CODE;
            }
        }
        if (output_path.has_value() && output_path->empty()) {
            std::println(stderr, "error: The output path must not be empty.");
            return core::EXIT_INVALID_INPUT_CODE;
        }
        if (log_level.has_value()) {
            core::log::Level level{};
            if (!core::log::parse_level(*log_level, level)) {
                std::println(stderr, "error: Unknown log level '{}'.", *log_level);
                return core::EXIT_INVALID_INPUT_CODE;
            }
            core::log::set_level(level);
        }
        // The configuration is read and parsed exactly once; the default
        // output path comes from the parsed experiment name. The size
        // guard of the command branch bounds the second argument read.
        const core::Result<LoadedConfig> loaded =
            load_config(std::string{argument_at(arguments, 1)});
        if (!loaded.has_value()) {
            return report_error(loaded.error());
        }
        if (!output_path.has_value()) {
            output_path = default_output_path(loaded->config);
        }
        return command_run(loaded->config, loaded->checksum_hex, *output_path);
    }
    if (command == "inspect" && arguments.size() == 2) {
        return command_inspect(std::string{argument_at(arguments, 1)});
    }
    if (command == "benchmark" && arguments.size() == 2 && argument_at(arguments, 1) == "gravity") {
        return command_benchmark();
    }
    if (command == "benchmark" && arguments.size() == 1) {
        std::println(stderr, "error: The benchmark command needs its module name, for "
                             "example 'genesis benchmark gravity'.");
        return core::EXIT_INVALID_INPUT_CODE;
    }
    if (command == "export" && arguments.size() >= 2) {
        // Presence tracking rejects an explicitly empty output path
        // instead of silently writing to the default location.
        std::optional<std::string> output_path;
        std::optional<std::string_view> format;
        for (std::size_t index = 2; index < arguments.size(); index += 2) {
            // The loop condition bounds the option read, and the size guard
            // bounds the value read; argument_at carries the invariant.
            const std::string_view option = argument_at(arguments, index);
            if (option == "--output" && index + 1 < arguments.size()) {
                output_path = std::string{argument_at(arguments, index + 1)};
            } else if (option == "--format" && index + 1 < arguments.size()) {
                format = argument_at(arguments, index + 1);
            } else {
                print_usage();
                return core::EXIT_INVALID_INPUT_CODE;
            }
        }
        if (output_path.has_value() && output_path->empty()) {
            std::println(stderr, "error: The output path must not be empty.");
            return core::EXIT_INVALID_INPUT_CODE;
        }
        const std::string_view chosen_format = format.value_or("");
        if (chosen_format != "csv") {
            std::println(stderr,
                         "error: Unknown export format '{}'; only 'csv' is "
                         "implemented.",
                         chosen_format);
            return core::EXIT_INVALID_INPUT_CODE;
        }
        if (!output_path.has_value()) {
            output_path = std::format(
                "{}.csv", fs::path{std::string{argument_at(arguments, 1)}}.stem().string());
        }
        return command_export(std::string{argument_at(arguments, 1)}, *output_path);
    }
    print_usage();
    return core::EXIT_INVALID_INPUT_CODE;
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 1) {
            return core::EXIT_INTERNAL_ERROR_CODE;
        }
        const std::span<char* const> all{argv, static_cast<std::size_t>(argc)};
        // subspan builds the argument view without pointer arithmetic; the
        // empty case is handled explicitly.
        return dispatch(argc > 1 ? std::span<const char* const>{all.subspan(1)}
                                 : std::span<const char* const>{});
    } catch (const std::exception& exception) {
        // The reporting helper is noexcept, so no exception escapes main.
        report_unexpected_failure(&exception);
        return core::EXIT_INTERNAL_ERROR_CODE;
    } catch (...) {
        report_unexpected_failure(nullptr);
        return core::EXIT_INTERNAL_ERROR_CODE;
    }
}
