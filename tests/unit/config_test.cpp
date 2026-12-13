// GENESIS unit tests: experiment configuration parsing and validation.
//
// The valid reference configuration is the two body circular orbit example
// documented in examples/gravity/two_body.toml. Invalid variants change one
// aspect at a time and assert a clear rejection, as required by GENESIS
// section 9.3: invalid input must never be silently replaced.

#include "test_framework.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"
#include "genesis/core/version.hpp"
#include "genesis/data/config.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/units/units.hpp"

using genesis::core::ErrorCode;
using genesis::data::ExperimentConfig;
using genesis::numerical::IntegratorKind;

namespace {

/// A minimal valid configuration in normalized units with two bodies.
/// Several callers mutate a copy of the returned text, so the value is
/// returned as an owning string.
std::string valid_config() { // NOLINT(modernize-use-string-view)
    return R"toml(
# Reference configuration.
schema_version = "0.1"
experiment_name = "two_body_reference"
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
time_step = 0.001
duration = 1.0

[output]
trajectory_interval = 10
diagnostics_interval = 1
format = "json"

[execution]
backend = "cpu"
precision = "float64"
threads = 1

[[bodies]]
mass = 0.5
position = [0.5, 0.0, 0.0]
velocity = [0.0, 0.5, 0.0]

[[bodies]]
mass = 0.5
position = [-0.5, 0.0, 0.0]
velocity = [0.0, -0.5, 0.0]
)toml";
}

[[nodiscard]] genesis::core::Result<ExperimentConfig> parse(const std::string& text) {
    return genesis::data::parse_experiment_config(text);
}

[[nodiscard]] genesis::core::Result<ExperimentConfig> parse_replacing(const std::string& from,
                                                                      const std::string& to) {
    std::string text = valid_config();
    const std::size_t position = text.find(from);
    GENESIS_CHECK(position != std::string::npos);
    text.replace(position, from.size(), to);
    return parse(text);
}

GENESIS_TEST(config, valid_reference_is_accepted) {
    const auto config = parse(valid_config());
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->schema_version == genesis::core::CONFIG_SCHEMA_VERSION);
    GENESIS_CHECK(config->experiment_name == "two_body_reference");
    GENESIS_CHECK(config->bodies.size() == 2);
    GENESIS_CHECK(config->planned_steps == 1000);
    // Initial sample plus every tenth step and the final step.
    GENESIS_CHECK(config->planned_samples == 101);
    GENESIS_CHECK(config->solver_method == IntegratorKind::VELOCITY_VERLET);
}

// The defaults check is one flat sequence over the documented default
// keys; splitting it would obscure which defaults are covered.
GENESIS_TEST(config, defaults_are_applied) { // NOLINT(readability-function-cognitive-complexity)
    std::string text = valid_config();
    // Drop the optional output and execution tables in one cut.
    const std::size_t output_begin = text.find("[output]");
    const std::size_t bodies_begin = text.find("[[bodies]]");
    GENESIS_CHECK(output_begin != std::string::npos);
    GENESIS_CHECK(bodies_begin != std::string::npos);
    text.erase(output_begin, bodies_begin - output_begin);
    const auto config = parse(text);
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->trajectory_interval == 1);
    GENESIS_CHECK(config->diagnostics_interval == 1);
    GENESIS_CHECK(config->output_format == "json");
    GENESIS_CHECK(config->backend == "cpu");
    GENESIS_CHECK(config->precision == "float64");
    GENESIS_CHECK(config->threads == 1);
    GENESIS_CHECK(config->limits.max_bodies == genesis::data::default_resource_limits().max_bodies);
    // The method key is optional and defaults to velocity_verlet.
    auto without_method = parse_replacing("method = \"velocity_verlet\"\n", "");
    GENESIS_CHECK(without_method.has_value());
    GENESIS_CHECK(without_method->solver_method == IntegratorKind::VELOCITY_VERLET);
}

GENESIS_TEST(config, unknown_key_is_rejected) {
    const auto config =
        parse_replacing("time_step = 0.001", "time_step = 0.001\nunknown_key = 1.0");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, duplicate_key_is_rejected) {
    const auto config =
        parse_replacing("time_step = 0.001", "time_step = 0.001\ntime_step = 0.002");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, duplicate_table_is_rejected) {
    // A second solver table header appears before the output table.
    const auto config = parse_replacing("[output]", "[solver]\ntime_step = 0.001\n\n[output]");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, unsupported_schema_is_rejected) {
    const auto config = parse_replacing("schema_version = \"0.1\"", "schema_version = \"0.2\"");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::UNSUPPORTED_SCHEMA);
    GENESIS_CHECK(config.error().message.contains("0.2"));
}

GENESIS_TEST(config, unknown_model_is_rejected) {
    const auto config =
        parse_replacing("model = \"gravity.newtonian_nbody\"", "model = \"gravity.relativistic\"");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, non_positive_mass_is_rejected) {
    const auto config = parse_replacing("mass = 0.5", "mass = 0.0");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_INPUT);
    const auto negative = parse_replacing("mass = 0.5", "mass = -1.0");
    GENESIS_CHECK(!negative.has_value());
    GENESIS_CHECK(negative.error().code == ErrorCode::INVALID_INPUT);
}

GENESIS_TEST(config, nan_mass_is_rejected) {
    // std::from_chars accepts the text "nan"; validation must reject it.
    const auto config = parse_replacing("mass = 0.5", "mass = nan");
    GENESIS_CHECK(!config.has_value());
}

GENESIS_TEST(config, non_finite_position_is_rejected) {
    const auto config = parse_replacing("position = [0.5, 0.0, 0.0]", "position = [inf, 0.0, 0.0]");
    GENESIS_CHECK(!config.has_value());
}

GENESIS_TEST(config, wrong_vector_length_is_rejected) {
    const auto config = parse_replacing("position = [0.5, 0.0, 0.0]", "position = [0.5, 0.0]");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, non_positive_time_step_is_rejected) {
    const auto config = parse_replacing("time_step = 0.001", "time_step = 0.0");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_INPUT);
}

GENESIS_TEST(config, negative_duration_is_rejected) {
    const auto config = parse_replacing("duration = 1.0", "duration = -1.0");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_INPUT);
}

GENESIS_TEST(config, zero_duration_is_accepted) {
    const auto config = parse_replacing("duration = 1.0", "duration = 0.0");
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->planned_steps == 0);
    GENESIS_CHECK(config->planned_samples == 1);
}

GENESIS_TEST(config, unknown_method_is_rejected) {
    const auto config =
        parse_replacing("method = \"velocity_verlet\"", "method = \"runge_kutta_45\"");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, all_methods_are_accepted) {
    const auto semi =
        parse_replacing("method = \"velocity_verlet\"", "method = \"semi_implicit_euler\"");
    GENESIS_CHECK(semi.has_value());
    GENESIS_CHECK(semi->solver_method == IntegratorKind::SEMI_IMPLICIT_EULER);
    const auto explicit_euler =
        parse_replacing("method = \"velocity_verlet\"", "method = \"explicit_euler\"");
    GENESIS_CHECK(explicit_euler.has_value());
    GENESIS_CHECK(explicit_euler->solver_method == IntegratorKind::EXPLICIT_EULER);
}

GENESIS_TEST(config, unknown_backend_is_rejected) {
    const auto config = parse_replacing("backend = \"cpu\"", "backend = \"cuda\"");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, multiple_threads_are_rejected) {
    const auto config = parse_replacing("threads = 1", "threads = 4");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, si_units_do_not_take_scales) {
    std::string text = valid_config();
    const std::size_t units_begin = text.find("[units]");
    const std::size_t parameters_begin = text.find("[model.parameters]");
    text.erase(units_begin, parameters_begin - units_begin);
    text.insert(units_begin, "[units]\nsystem = \"si\"\n\n");
    const auto config = parse(text);
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->unit_convention.kind == genesis::units::SystemKind::SI);
    // Adding scales to an SI configuration must be rejected.
    std::string with_scales = text;
    with_scales.replace(with_scales.find("system = \"si\""), std::string("system = \"si\"").size(),
                        "system = \"si\"\nmass_scale = 2.0");
    const auto rejected = parse(with_scales);
    GENESIS_CHECK(!rejected.has_value());
}

GENESIS_TEST(config, normalized_units_require_scales) {
    std::string text = valid_config();
    const std::size_t units_begin = text.find("[units]");
    const std::size_t parameters_begin = text.find("[model.parameters]");
    text.erase(units_begin, parameters_begin - units_begin);
    text.insert(units_begin, "[units]\nsystem = \"normalized\"\n\n");
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, missing_bodies_are_rejected) {
    std::string text = valid_config();
    const std::size_t bodies_begin = text.find("[[bodies]]");
    GENESIS_CHECK(bodies_begin != std::string::npos);
    text.erase(bodies_begin);
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, step_limit_is_enforced) {
    const auto config =
        parse_replacing("duration = 1.0", "duration = 100.0\n\n[limits]\nmax_steps = 1000");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
}

GENESIS_TEST(config, sample_limit_is_enforced) {
    const auto config =
        parse_replacing("duration = 1.0", "duration = 100.0\n\n[limits]\nmax_output_samples = 10");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
}

GENESIS_TEST(config, body_limit_is_enforced) {
    std::string text = valid_config();
    text += "\n[limits]\nmax_bodies = 1\n";
    const auto limited = parse(text);
    GENESIS_CHECK(!limited.has_value());
    GENESIS_CHECK(limited.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
}

GENESIS_TEST(config, invalid_utf8_is_rejected) {
    std::string text = valid_config();
    text += "\n# \xFF\xFE comment\n";
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, unsupported_syntax_is_rejected) {
    // Multi line constructs, booleans, dotted keys, and dates are outside
    // the documented subset.
    const auto config = parse_replacing("time_step = 0.001", "time_step = true");
    GENESIS_CHECK(!config.has_value());
    const auto dotted = parse_replacing("[solver]\n", "[solver]\nsection.key = 1.0\n");
    GENESIS_CHECK(!dotted.has_value());
}

GENESIS_TEST(config, error_messages_name_the_line) {
    const auto config = parse_replacing("time_step = 0.001", "time_step = 0.001\nbogus = 2");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().message.contains("Line "));
}

GENESIS_TEST(config, step_count_snaps_to_exact_multiples) {
    // duration 1.0 with step 0.1 is exactly ten steps; the 4 ulp correction
    // must not plan eleven.
    const auto config = parse_replacing("time_step = 0.001", "time_step = 0.1");
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->planned_steps == 10);
    // 1.0 / 0.3 is not close to an integer, so four steps are planned.
    const auto remainder = parse_replacing("time_step = 0.001", "time_step = 0.3");
    GENESIS_CHECK(remainder.has_value());
    GENESIS_CHECK(remainder->planned_steps == 4);
}

GENESIS_TEST(config, step_count_snaps_to_multiples_from_above) {
    // 0.07 / 0.01 evaluates to 7.000000000000001 in binary64: one unit in the
    // last place above the exact multiple. The correction must snap down to
    // seven steps rather than planning eight, whose end time would exceed
    // the requested duration by a full step.
    const auto above = [&] {
        std::string text = valid_config();
        text.replace(text.find("time_step = 0.001"), std::string("time_step = 0.001").size(),
                     "time_step = 0.01");
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.07");
        return parse(text);
    }();
    GENESIS_CHECK(above.has_value());
    GENESIS_CHECK(above->planned_steps == 7);
    // 0.28 / 0.01 evaluates to 28.000000000000004, the same case further
    // above the multiple.
    const auto far_above = [&] {
        std::string text = valid_config();
        text.replace(text.find("time_step = 0.001"), std::string("time_step = 0.001").size(),
                     "time_step = 0.01");
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.28");
        return parse(text);
    }();
    GENESIS_CHECK(far_above.has_value());
    GENESIS_CHECK(far_above->planned_steps == 28);
}

GENESIS_TEST(config, missing_body_keys_are_rejected) {
    // A body entry without its velocity must be rejected, not defaulted to
    // the zero vector (GENESIS section 9.3).
    const auto without_velocity =
        parse_replacing("velocity = [0.0, 0.5, 0.0]", "# velocity omitted");
    GENESIS_CHECK(!without_velocity.has_value());
    GENESIS_CHECK(without_velocity.error().code == ErrorCode::INVALID_CONFIGURATION);
    GENESIS_CHECK(without_velocity.error().message.contains("velocity"));
    // The same holds for a missing position.
    const auto without_position =
        parse_replacing("position = [0.5, 0.0, 0.0]", "# position omitted");
    GENESIS_CHECK(!without_position.has_value());
    GENESIS_CHECK(without_position.error().code == ErrorCode::INVALID_CONFIGURATION);
    GENESIS_CHECK(without_position.error().message.contains("position"));
    // And for a missing mass; the message names the body index.
    const auto without_mass = parse_replacing("mass = 0.5", "# mass omitted");
    GENESIS_CHECK(!without_mass.has_value());
    GENESIS_CHECK(without_mass.error().message.contains("mass"));
}

GENESIS_TEST(config, integer_leading_zeros_are_rejected) {
    // TOML 1.0 forbids leading zeros on integers.
    const auto config = parse_replacing("trajectory_interval = 10", "trajectory_interval = 007");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, strings_reject_unescaped_quotes) {
    // An unescaped quote inside a quoted value is not the documented
    // grammar; the one line remains of multi line string syntax is
    // rejected instead of parsed with different semantics.
    const auto embedded = parse_replacing(R"(experiment_name = "two_body_reference")",
                                          R"(experiment_name = "a""b"")");
    GENESIS_CHECK(!embedded.has_value());
    GENESIS_CHECK(embedded.error().code == ErrorCode::INVALID_CONFIGURATION);
    const auto triple = parse_replacing(R"(experiment_name = "two_body_reference")",
                                        R"(experiment_name = """audit"""")");
    GENESIS_CHECK(!triple.has_value());
    GENESIS_CHECK(triple.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, diagnostics_samples_count_toward_the_size_limit) {
    // Ten steps with a trajectory interval of ten record two trajectory
    // samples, and a diagnostics interval of one records eleven diagnostics
    // samples. With two bodies and the reference name the estimate is
    // 8192 + 6 * 18 + 2 * (128 + 2 * 160) + 11 * 640 + 2 * 512 = 17260
    // bytes, so the limit of 8192 bytes must reject the plan and a limit
    // of 20480 bytes must accept it.
    const auto rejected = [&] {
        std::string text = valid_config();
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.01");
        text += "\n[limits]\nmax_output_file_bytes = 8192\n";
        return parse(text);
    }();
    GENESIS_CHECK(!rejected.has_value());
    GENESIS_CHECK(rejected.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
    // The same plan with a limit above the estimate is accepted.
    const auto accepted = [&] {
        std::string text = valid_config();
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.01");
        text += "\n[limits]\nmax_output_file_bytes = 20480\n";
        return parse(text);
    }();
    GENESIS_CHECK(accepted.has_value());
    GENESIS_CHECK(accepted->planned_steps == 10);
}

GENESIS_TEST(config, escaped_names_count_toward_the_size_limit) {
    // The estimate counts the escaped form of the experiment name: every
    // character of the name may occupy six serialized characters, so a
    // name of one hundred backslashes consumes six hundred estimated bytes
    // although its raw length is one hundred. The reference plan estimates
    // 17260 bytes; with the escaped name the estimate is 17752 bytes, so a
    // limit between the two must reject the escaped plan and accept the
    // reference plan.
    constexpr int BACKSLASH_NAME_LENGTH = 100;
    const auto backslash_name_line = [] {
        std::string line = "experiment_name = \"";
        for (int index = 0; index < BACKSLASH_NAME_LENGTH; ++index) {
            line += "\\\\";
        }
        line += '"';
        return line;
    }();
    const auto plan_with_limit = [&backslash_name_line](std::uint64_t limit) {
        std::string text = valid_config();
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.01");
        text.replace(text.find(R"(experiment_name = "two_body_reference")"),
                     std::string_view{R"(experiment_name = "two_body_reference")"}.size(),
                     backslash_name_line);
        text += std::format("\n[limits]\nmax_output_file_bytes = {}\n", limit);
        return parse(text);
    };
    // The reference plan with the smaller name stays inside the limit.
    const auto with_plain_name = [&] {
        std::string text = valid_config();
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 0.01");
        text += "\n[limits]\nmax_output_file_bytes = 17408\n";
        return parse(text);
    }();
    GENESIS_CHECK(with_plain_name.has_value());
    // The same plan with the escaped name exceeds the limit.
    const auto with_escaped_name = plan_with_limit(17408);
    GENESIS_CHECK(!with_escaped_name.has_value());
    GENESIS_CHECK(with_escaped_name.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
    // A generous limit accepts the escaped name again.
    const auto with_generous_limit = plan_with_limit(65536);
    GENESIS_CHECK(with_generous_limit.has_value());
}

GENESIS_TEST(config, raw_control_characters_in_strings_are_rejected) {
    // TOML 1.0 permits only the tab character inside a basic string in
    // raw form; the four documented escapes cannot express any other
    // control character, so its raw form is rejected instead of stored.
    std::string text = valid_config();
    std::string with_control = "experiment_name = \"a";
    with_control.push_back('\u0001');
    with_control += "b\"";
    text.replace(text.find(R"(experiment_name = "two_body_reference")"),
                 std::string_view{R"(experiment_name = "two_body_reference")"}.size(),
                 with_control);
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
    // The tab character stays valid in raw form.
    std::string text_with_tab = valid_config();
    text_with_tab.replace(text_with_tab.find(R"(experiment_name = "two_body_reference")"),
                          std::string_view{R"(experiment_name = "two_body_reference")"}.size(),
                          "experiment_name = \"a\tb\"");
    const auto with_tab = parse(text_with_tab);
    GENESIS_CHECK(with_tab.has_value());
    GENESIS_CHECK(with_tab->experiment_name == "a\tb");
}

GENESIS_TEST(config, schema_version_gates_before_other_content) {
    // A file from a future schema that also carries keys this parser does
    // not know is rejected by its version alone, so the schema version
    // stays the gate for future formats (ADR-008) and not the new syntax.
    std::string text = valid_config();
    text.replace(text.find(R"(schema_version = "0.1")"),
                 std::string_view{R"(schema_version = "0.1")"}.size(),
                 "future_key = 1.0\nschema_version = \"0.2\"");
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::UNSUPPORTED_SCHEMA);
}

GENESIS_TEST(config, schema_version_gates_over_malformed_earlier_lines) {
    // The gate holds whatever else the file contains: a line before the
    // version declaration that is malformed cannot stop the scan, so the
    // unsupported version still decides the rejection and the malformed
    // line never becomes the reported reason.
    std::string text = valid_config();
    text.replace(text.find(R"(schema_version = "0.1")"),
                 std::string_view{R"(schema_version = "0.1")"}.size(),
                 "experiment_name = \"unclosed\nschema_version = \"0.2\"");
    const auto config = parse(text);
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::UNSUPPORTED_SCHEMA);
}

GENESIS_TEST(config, delete_character_in_string_is_rejected) {
    // TOML 1.0 excludes the delete character, U+007F, from the raw form
    // of a basic string, and the four documented escapes cannot express
    // it, so its raw form is rejected like the other control characters.
    const auto config =
        parse_replacing("experiment_name = \"two_body_reference\"", "experiment_name = \"a\x7F"
                                                                    "b\"");
    GENESIS_CHECK(!config.has_value());
    GENESIS_CHECK(config.error().code == ErrorCode::INVALID_CONFIGURATION);
}

GENESIS_TEST(config, overflowing_step_ratio_is_rejected) {
    // A finite duration and a finite step whose quotient overflows must be
    // rejected before any integer conversion; it must never plan zero steps
    // silently. Both values pass the documented per key rules.
    const auto extreme = [&] {
        std::string text = valid_config();
        text.replace(text.find("time_step = 0.001"), std::string("time_step = 0.001").size(),
                     "time_step = 1e-300");
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 1e300");
        return parse(text);
    }();
    GENESIS_CHECK(!extreme.has_value());
    GENESIS_CHECK(extreme.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
    // A finite but astronomically large quotient is rejected the same way.
    const auto huge = [&] {
        std::string text = valid_config();
        text.replace(text.find("time_step = 0.001"), std::string("time_step = 0.001").size(),
                     "time_step = 1e-10");
        text.replace(text.find("duration = 1.0"), std::string("duration = 1.0").size(),
                     "duration = 1e30");
        return parse(text);
    }();
    GENESIS_CHECK(!huge.has_value());
    GENESIS_CHECK(huge.error().code == ErrorCode::RESOURCE_LIMIT_EXCEEDED);
}

GENESIS_TEST(config, tiny_positive_duration_plans_one_step) {
    const auto config = parse_replacing("duration = 1.0", "duration = 1e-30");
    GENESIS_CHECK(config.has_value());
    GENESIS_CHECK(config->planned_steps == 1);
}

} // namespace

GENESIS_TEST_MAIN()
