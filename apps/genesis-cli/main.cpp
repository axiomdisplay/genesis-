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

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <numbers>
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
#include "genesis/numerical/integrators.hpp"
#include "genesis/units/units.hpp"

namespace {

namespace fs = std::filesystem;
namespace core = genesis::core;
namespace data = genesis::data;
namespace experiment = genesis::experiment;
namespace numerical = genesis::numerical;
namespace physics = genesis::physics;
namespace units = genesis::units;

constexpr int EXIT_SUCCESS_CODE = 0;
constexpr int EXIT_INTERNAL_ERROR_CODE = 1;
constexpr int EXIT_INVALID_CONFIGURATION_CODE = 2;
constexpr int EXIT_UNSUPPORTED_SCHEMA_CODE = 3;
constexpr int EXIT_NUMERICAL_FAILURE_CODE = 4;
constexpr int EXIT_STORAGE_FAILURE_CODE = 5;
constexpr int EXIT_RESOURCE_LIMIT_CODE = 6;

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

[[nodiscard]] int report_error(const core::Error& error) {
    core::log::error("cli", error.message);
    std::println(stderr, "error: {}", error.message);
    return core::exit_code_for(error.code);
}

[[nodiscard]] int command_version() {
    std::println("genesis {}", core::GENESIS_VERSION);
    return EXIT_SUCCESS_CODE;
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
    return EXIT_SUCCESS_CODE;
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
        return EXIT_SUCCESS_CODE;
    case data::CompletionKind::NUMERICAL_FAILURE:
        std::println(stderr, "error: {}", run->completion.detail);
        return EXIT_NUMERICAL_FAILURE_CODE;
    case data::CompletionKind::RESOURCE_LIMIT_REACHED:
        std::println(stderr, "error: {}", run->completion.detail);
        return EXIT_RESOURCE_LIMIT_CODE;
    }
    return EXIT_INTERNAL_ERROR_CODE;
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
    return EXIT_SUCCESS_CODE;
}

[[nodiscard]] int command_export(const std::string& path, const std::string& output_path) {
    const core::Result<data::ExperimentOutput> record = data::load_experiment_output(path);
    if (!record.has_value()) {
        return report_error(record.error());
    }
    const std::string csv = data::export_trajectory_csv(*record);
    const std::string temporary_path = std::format("{}.tmp", output_path);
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
    return EXIT_SUCCESS_CODE;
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
    config.time_step = 0.001;
    config.duration = 0.1;
    config.trajectory_interval = 50;
    config.diagnostics_interval = 50;
    config.output_format = "json";
    config.backend = "cpu";
    config.precision = "float64";
    config.threads = 1;
    config.limits = data::default_resource_limits();
    config.bodies = std::move(bodies);
    config.planned_steps = 100;
    config.planned_samples = 3;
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
        bodies.push_back(physics::gravity::Body{1.0, Vec3{-0.97000436, 0.24308753, 0.0},
                                                Vec3{0.4662036850, 0.4323657300, 0.0}});
        bodies.push_back(physics::gravity::Body{1.0, Vec3{0.97000436, -0.24308753, 0.0},
                                                Vec3{0.4662036850, 0.4323657300, 0.0}});
        bodies.push_back(
            physics::gravity::Body{1.0, Vec3{0.0, 0.0, 0.0}, Vec3{-0.93240737, -0.86473146, 0.0}});
        return bodies;
    }
    for (std::size_t index = 0; index < count; ++index) {
        const double angle =
            2.0 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(count);
        bodies.push_back(physics::gravity::Body{
            1.0, Vec3{std::cos(angle), std::sin(angle), 0.1 * std::sin(3.0 * angle)},
            Vec3{0.0, 0.0, 0.0}});
    }
    return bodies;
}

[[nodiscard]] int command_benchmark() {
    // Benchmark cases of GENESIS.md section 21.2 that stay small enough for
    // an ordinary machine; the 1,000 and 10,000 body cases of that section
    // remain available through a configuration with raised limits.
    constexpr std::array BENCHMARK_SIZES = {std::size_t{2}, std::size_t{3}, std::size_t{10},
                                            std::size_t{100}};
    std::println("genesis gravity benchmark, software {} ({})", core::GENESIS_VERSION,
                 core::current_build_info().git_commit);
    std::println("backend cpu, precision float64, integrator velocity_verlet, "
                 "time step 0.001, 100 steps per case.");
    std::println("Record the hardware, operating system, and load of this machine "
                 "alongside the numbers.");
    std::println("{:>8} {:>14} {:>18} {:>16} {:>18}", "bodies", "wall clock s", "force evaluations",
                 "pair interactions", "steps per second");
    for (const std::size_t size : BENCHMARK_SIZES) {
        const data::ExperimentConfig config =
            benchmark_config(benchmark_bodies(size), std::format("benchmark_{}", size));
        const core::Result<data::ExperimentOutput> run =
            experiment::run_experiment(config, "benchmark");
        if (!run.has_value()) {
            return report_error(run.error());
        }
        if (run->completion.kind != data::CompletionKind::COMPLETED) {
            return report_error(
                core::make_error(core::ErrorCode::INTERNAL_ERROR,
                                 std::format("The benchmark case with {} bodies did not "
                                             "complete: {}.",
                                             size, run->completion.detail)));
        }
        const double steps_per_second = run->statistics.steps_executed > 0
                                            ? static_cast<double>(run->statistics.steps_executed) /
                                                  run->statistics.wall_clock_seconds
                                            : 0.0;
        std::println("{:>8} {:>14.6} {:>18} {:>16} {:>18.0}", size,
                     run->statistics.wall_clock_seconds, run->statistics.force_evaluations,
                     run->statistics.pair_interactions, steps_per_second);
    }
    return EXIT_SUCCESS_CODE;
}

[[nodiscard]] int dispatch(std::span<const char* const> arguments) {
    if (arguments.empty()) {
        print_usage();
        return EXIT_INVALID_CONFIGURATION_CODE;
    }
    const std::string_view command = arguments[0];
    if (command == "--version") {
        return command_version();
    }
    if (command == "validate" && arguments.size() == 2) {
        return command_validate(arguments[1]);
    }
    if (command == "run" && arguments.size() >= 2) {
        std::string output_path;
        std::string_view log_level;
        for (std::size_t index = 2; index < arguments.size(); index += 2) {
            if (const std::string_view option = arguments[index];
                option == "--output" && index + 1 < arguments.size()) {
                output_path = arguments[index + 1];
            } else if (option == "--log-level" && index + 1 < arguments.size()) {
                log_level = arguments[index + 1];
            } else {
                print_usage();
                return EXIT_INVALID_CONFIGURATION_CODE;
            }
        }
        if (!log_level.empty()) {
            core::log::Level level{};
            if (!core::log::parse_level(log_level, level)) {
                std::println(stderr, "error: Unknown log level '{}'.", log_level);
                return EXIT_INVALID_CONFIGURATION_CODE;
            }
            core::log::set_level(level);
        }
        // The configuration is read and parsed exactly once; the default
        // output path comes from the parsed experiment name.
        const core::Result<LoadedConfig> loaded = load_config(arguments[1]);
        if (!loaded.has_value()) {
            return report_error(loaded.error());
        }
        if (output_path.empty()) {
            output_path = default_output_path(loaded->config);
        }
        return command_run(loaded->config, loaded->checksum_hex, output_path);
    }
    if (command == "inspect" && arguments.size() == 2) {
        return command_inspect(arguments[1]);
    }
    if (command == "benchmark" && arguments.size() == 2 &&
        std::string_view{arguments[1]} == "gravity") {
        return command_benchmark();
    }
    if (command == "benchmark" && arguments.size() == 1) {
        std::println(stderr, "error: The benchmark command needs its module name, for "
                             "example 'genesis benchmark gravity'.");
        return EXIT_INVALID_CONFIGURATION_CODE;
    }
    if (command == "export" && arguments.size() >= 2) {
        std::string output_path;
        std::string_view format;
        for (std::size_t index = 2; index < arguments.size(); index += 2) {
            const std::string_view option = arguments[index];
            if (option == "--output" && index + 1 < arguments.size()) {
                output_path = arguments[index + 1];
            } else if (option == "--format" && index + 1 < arguments.size()) {
                format = arguments[index + 1];
            } else {
                print_usage();
                return EXIT_INVALID_CONFIGURATION_CODE;
            }
        }
        if (format != "csv") {
            std::println(stderr,
                         "error: Unknown export format '{}'; only 'csv' is "
                         "implemented.",
                         format);
            return EXIT_INVALID_CONFIGURATION_CODE;
        }
        if (output_path.empty()) {
            output_path = std::format("{}.csv", fs::path{arguments[1]}.stem().string());
        }
        return command_export(arguments[1], output_path);
    }
    print_usage();
    return EXIT_INVALID_CONFIGURATION_CODE;
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 1) {
            return EXIT_INTERNAL_ERROR_CODE;
        }
        const std::span<char* const> all{argv, static_cast<std::size_t>(argc)};
        return dispatch(argc > 1 ? std::span<const char* const>{all.begin() + 1, all.end()}
                                 : std::span<const char* const>{});
    } catch (const std::exception& exception) {
        std::println(stderr, "error: An unexpected failure occurred: {}", exception.what());
        return EXIT_INTERNAL_ERROR_CODE;
    } catch (...) {
        std::println(stderr, "error: An unexpected failure occurred.");
        return EXIT_INTERNAL_ERROR_CODE;
    }
}
