// GENESIS integration tests: command line behavior.
//
// The tests invoke the built genesis command through std::system and check
// the documented exit codes of docs/user-guide/build-and-usage.md. This
// test binary requires a POSIX host, which is part of the declared test
// environment of docs/developer-guide/testing.md.

#include "test_framework.hpp"

#include <sys/wait.h> // NOLINT(misc-include-cleaner)
// The wait status macros below come from this system header, which the
// analysis tool does not model for macros.

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <system_error>

namespace {

namespace fs = std::filesystem;

// Exit code returned when the command could not run at all.
constexpr int COMMAND_NOT_RUN = 127;

const std::string VALID_CONFIG = R"toml(
schema_version = "0.1"
experiment_name = "cli_test"
model = "gravity.newtonian_nbody"

[units]
system = "normalized"
mass_scale = 1.0
length_scale = 1.0
time_scale = 1.0

[model.parameters]
gravitational_constant = 1.0
softening_length = 0.0

[solver]
method = "velocity_verlet"
time_step = 0.01
duration = 0.1

[[bodies]]
mass = 0.5
position = [0.5, 0.0, 0.0]
velocity = [0.0, 0.5, 0.0]

[[bodies]]
mass = 0.5
position = [-0.5, 0.0, 0.0]
velocity = [0.0, -0.5, 0.0]
)toml";

/// Writes the content to a file of the given name below the shared
/// temporary directory of the suite. Every call site passes the literal
/// file name first, matching the documented configuration names.
std::string write_file(const std::string& name, // NOLINT(bugprone-easily-swappable-parameters)
                       const std::string& content) {
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    fs::create_directories(directory);
    const fs::path path = directory / name;
    std::ofstream file{path, std::ios::binary | std::ios::trunc};
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    return path.string();
}

/// Runs the command and returns its exit code, or the sentinel when the
/// process could not run.
int run_cli(const std::string& arguments) {
    const std::string command = std::format("'{}' {}", GENESIS_CLI_PATH, arguments);
    // The command line interface is a separate process; invoking it
    // through the shell is the documented test approach of this POSIX
    // host suite (docs/developer-guide/testing.md).
    const int status = std::system(command.c_str()); // NOLINT(bugprone-command-processor)
    if (status == -1 || !WIFEXITED(status)) {        // NOLINT(misc-include-cleaner)
        return COMMAND_NOT_RUN;
    }
    return WEXITSTATUS(status); // NOLINT(misc-include-cleaner)
}

GENESIS_TEST(cli, version_prints_and_exits_zero) {
    GENESIS_CHECK(run_cli("--version") == 0);
}

GENESIS_TEST(cli, version_rejects_extra_arguments) {
    // The version query takes no further argument; an extra one is an
    // unknown command line and reports the invalid input code, like
    // every other arity violation.
    GENESIS_CHECK(run_cli("--version extra") == 2);
}

GENESIS_TEST(cli, validate_accepts_valid_config) {
    const std::string path = write_file("valid.toml", VALID_CONFIG);
    GENESIS_CHECK(run_cli(std::format("validate '{}'", path)) == 0);
}

GENESIS_TEST(cli, validate_rejects_invalid_config) {
    std::string broken = VALID_CONFIG;
    broken.replace(broken.find("time_step = 0.01"), std::string("time_step = 0.01").size(),
                   "time_step = 0.0");
    const std::string path = write_file("broken.toml", broken);
    GENESIS_CHECK(run_cli(std::format("validate '{}'", path)) == 2);
}

GENESIS_TEST(cli, validate_rejects_unknown_schema) {
    std::string future = VALID_CONFIG;
    constexpr std::string_view SCHEMA_FROM = "\"0.1\"";
    constexpr std::string_view SCHEMA_TO = "\"0.2\"";
    future.replace(future.find(SCHEMA_FROM), SCHEMA_FROM.size(), SCHEMA_TO);
    const std::string path = write_file("future.toml", future);
    GENESIS_CHECK(run_cli(std::format("validate '{}'", path)) == 3);
}

GENESIS_TEST(cli, run_writes_output_and_inspect_reads_it) {
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    const std::string output_path = (directory / "cli_test.genesis.json").string();
    std::filesystem::remove(output_path);
    GENESIS_CHECK(run_cli(std::format("run '{}' --output '{}'", config_path, output_path)) == 0);
    GENESIS_CHECK(fs::exists(output_path));
    GENESIS_CHECK(run_cli(std::format("inspect '{}'", output_path)) == 0);
    // No temporary file is left behind; the temporary name carries a
    // timestamp suffix.
    bool temporary_leftover = false;
    for (const fs::directory_entry& entry : fs::directory_iterator(directory)) {
        if (entry.path().filename().string().starts_with("cli_test.genesis.json.tmp")) {
            temporary_leftover = true;
        }
    }
    GENESIS_CHECK(!temporary_leftover);
}

GENESIS_TEST(cli, run_reports_singular_input_as_numerical_failure) {
    std::string singular = VALID_CONFIG;
    const std::string from = "position = [-0.5, 0.0, 0.0]";
    const std::string to = "position = [0.5, 0.0, 0.0]";
    singular.replace(singular.find(from), from.size(), to);
    const std::string path = write_file("singular.toml", singular);
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    const std::string output_path = (directory / "singular.genesis.json").string();
    GENESIS_CHECK(run_cli(std::format("run '{}' --output '{}'", path, output_path)) == 4);
}

GENESIS_TEST(cli, run_reports_resource_limit) {
    std::string limited = VALID_CONFIG;
    limited += "\n[limits]\nmax_steps = 2\n";
    const std::string path = write_file("limited.toml", limited);
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    const std::string output_path = (directory / "limited.genesis.json").string();
    GENESIS_CHECK(run_cli(std::format("run '{}' --output '{}'", path, output_path)) == 6);
}

GENESIS_TEST(cli, export_writes_csv) {
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    const std::string output_path = (directory / "cli_test.genesis.json").string();
    GENESIS_CHECK(run_cli(std::format("run '{}' --output '{}'", config_path, output_path)) == 0);
    const std::string csv_path = (directory / "cli_test.csv").string();
    GENESIS_CHECK(
        run_cli(std::format("export '{}' --format csv --output '{}'", output_path, csv_path)) == 0);
    GENESIS_CHECK(fs::exists(csv_path));
    std::error_code size_error;
    GENESIS_CHECK(fs::file_size(csv_path, size_error) > 50);
}

GENESIS_TEST(cli, missing_file_is_a_storage_failure) {
    GENESIS_CHECK(run_cli("inspect 'this_file_does_not_exist.json'") == 5);
}

GENESIS_TEST(cli, unknown_command_is_invalid_configuration) {
    GENESIS_CHECK(run_cli("teleport somewhere") == 2);
}

GENESIS_TEST(cli, log_level_option_is_accepted) {
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    GENESIS_CHECK(run_cli(std::format("run '{}' --log-level trace", config_path)) == 0);
    GENESIS_CHECK(run_cli(std::format("run '{}' --log-level debug", config_path)) == 0);
}

GENESIS_TEST(cli, invalid_log_level_is_rejected) {
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    GENESIS_CHECK(run_cli(std::format("run '{}' --log-level loud", config_path)) == 2);
}

GENESIS_TEST(cli, empty_log_level_is_rejected) {
    // An explicitly empty level is an invalid value, not an absent flag;
    // the command must not silently run at the default level.
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    GENESIS_CHECK(run_cli(std::format("run '{}' --log-level ''", config_path)) == 2);
}

GENESIS_TEST(cli, empty_output_path_is_rejected) {
    // An explicitly empty output path is an invalid value; the run command
    // must reject it instead of silently writing the default location.
    std::string config = VALID_CONFIG;
    config.replace(config.find("cli_test"), std::string("cli_test").size(), "empty_output");
    const std::string config_path = write_file("empty_output.toml", config);
    const std::string default_output = "empty_output.genesis.json";
    std::filesystem::remove(default_output);
    GENESIS_CHECK(run_cli(std::format("run '{}' --output ''", config_path)) == 2);
    GENESIS_CHECK(!fs::exists(default_output));
}

GENESIS_TEST(cli, empty_export_output_path_is_rejected) {
    // The export command rejects an explicitly empty output path instead
    // of silently writing the default location.
    const std::string config_path = write_file("valid.toml", VALID_CONFIG);
    const fs::path directory = fs::temp_directory_path() / "genesis_cli_tests";
    const std::string output_path = (directory / "cli_test.genesis.json").string();
    GENESIS_CHECK(run_cli(std::format("run '{}' --output '{}'", config_path, output_path)) == 0);
    const std::string default_output = "cli_test.csv";
    std::filesystem::remove(default_output);
    GENESIS_CHECK(run_cli(std::format("export '{}' --format csv --output ''", output_path)) == 2);
    GENESIS_CHECK(!fs::exists(default_output));
}

GENESIS_TEST(cli, benchmark_runs_all_cases) {
    GENESIS_CHECK(run_cli("benchmark gravity") == 0);
    // A benchmark without its module name is a usage error.
    GENESIS_CHECK(run_cli("benchmark") == 2);
}

} // namespace

GENESIS_TEST_MAIN()
