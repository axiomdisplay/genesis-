// GENESIS data: experiment configuration parsing and validation.
//
// The accepted input is the strict TOML subset defined in
// docs/user-guide/configuration-schema.md: comments, single line strings,
// integers, floating point numbers, and arrays of three numbers. Every
// other TOML construct is rejected, as are unknown keys, duplicate keys,
// and values outside their documented ranges. Parsing errors name the
// offending line.
//
// The plan (step count, sample count, output size estimate) is computed
// here so that resource limits reject a run before it allocates output
// memory, as required by GENESIS sections 9.3 and 23.2.

#include "genesis/data/config.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

#include "genesis/core/error.hpp"
#include "genesis/core/version.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/model.hpp"
#include "genesis/units/units.hpp"
#include "text_utilities.hpp"

namespace genesis::data {

namespace {

/// Plans the number of steps for one run: ceil(duration / time_step), with
/// a correction tolerance of four units in the last place of the quotient so
/// that a duration which is an exact multiple of the step size plans that
/// multiple exactly. The decimal division of two exact multiples can round
/// to either side of the true integer, so the correction snaps to the
/// nearest integer in both directions; a quotient further than four units
/// in the last place from any integer keeps the ceiling. Any positive
/// duration plans at least one step.
///
/// The quotient is bounded before any conversion to an integer: a quotient
/// that is not finite or that exceeds MAX_SCHEMA_INTEGER is rejected,
/// because converting such a value to an integer is undefined behavior.
[[nodiscard]] core::Result<std::uint64_t> plan_steps(double duration, double time_step) {
    if (duration == 0.0) {
        return static_cast<std::uint64_t>(0);
    }
    const double quotient = duration / time_step;
    if (!std::isfinite(quotient)) {
        return std::unexpected(
            core::make_error(core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
                             "The requested duration divided by the time step is not a finite "
                             "number."));
    }
    if (quotient > static_cast<double>(MAX_SCHEMA_INTEGER)) {
        return std::unexpected(
            core::make_error(core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
                             std::format("The run plans more than {} steps for the requested "
                                         "duration and time step.",
                                         MAX_SCHEMA_INTEGER)));
    }
    const auto nearest = static_cast<double>(std::llround(quotient));
    const double tolerance = 4.0 * std::abs(quotient) * std::numeric_limits<double>::epsilon();
    std::uint64_t steps = 0;
    if (std::abs(quotient - nearest) <= tolerance) {
        steps = static_cast<std::uint64_t>(nearest);
    } else {
        steps = static_cast<std::uint64_t>(std::ceil(quotient));
    }
    // A positive duration shorter than one step still advances one step.
    return steps == 0 ? static_cast<std::uint64_t>(1) : steps;
}

/// Upper bound on the serialized size of one recorded body in one
/// trajectory sample, in bytes. A double is written with at most 24
/// characters; six values plus separators fit within 160 bytes.
constexpr double TRAJECTORY_BYTES_PER_SAMPLE_BODY = 160.0;
/// Upper bound on the fixed serialized size of one trajectory sample, in
/// bytes: the step index, the time value, the keys, and the brackets. The
/// step index needs at most 20 characters and the time value at most 24,
/// and the surrounding keys and brackets need fewer than 84 in total.
constexpr double TRAJECTORY_BYTES_PER_SAMPLE = 128.0;
/// Upper bound on the serialized size of one diagnostics sample, in
/// bytes. The sample holds one integer step index of at most 20 characters
/// and thirteen doubles of at most 24 characters each, which is 332
/// characters of number text; the key tokens, separators, and brackets
/// together need fewer than 200 more, so the total stays below 640 bytes.
constexpr double DIAGNOSTIC_BYTES_PER_SAMPLE = 640.0;
/// Upper bound on the serialized size of one body across the two complete
/// state records, in bytes: mass, position, and velocity in the initial
/// and the final state. Each of the six numbers needs at most 24
/// characters, and the keys, separators, and brackets stay below the bound.
constexpr double STATE_BYTES_PER_BODY = 512.0;
/// Fixed serialization overhead bound: headers, metadata, and the embedded
/// diagnostics definitions. The measured fixed content of a record stays
/// below five thousand bytes; the bound leaves a wide margin. The
/// experimenter supplied name is counted separately because its length is
/// user controlled.
constexpr double OUTPUT_OVERHEAD_BYTES = 8192.0;
/// Upper bound on the serialized size of the experiment name, per raw
/// character. The JSON writer escapes every character that needs escaping
/// into at most six characters, so the escaped name occupies at most six
/// times its raw length; the record writes the name once.
constexpr double NAME_BYTES_PER_CHARACTER = 6.0;

/// First code point above the control characters of US ASCII; the tab
/// character below it is the only control character a basic string may
/// hold in raw form (TOML 1.0).
constexpr unsigned CONTROL_LIMIT = 0x20;
/// The delete character, Unicode U+007F. TOML 1.0 excludes it from the
/// raw form of a basic string, and the four documented escapes of the
/// schema cannot express it, so its raw form is rejected like the other
/// control characters.
constexpr unsigned DELETE_CHARACTER = 0x7F;

enum class Section : std::uint8_t {
    ROOT,
    UNITS,
    MODEL_PARAMETERS,
    SOLVER,
    OUTPUT,
    EXECUTION,
    LIMITS,
    BODIES,
};

/// Parses one scalar token as an integer. Rejects empty tokens, leading
/// plus signs, leading zeros, and trailing content, following the integer
/// grammar of TOML 1.0; the negative zero itself remains a valid value.
[[nodiscard]] bool parse_integer(std::string_view token, std::int64_t& value) noexcept {
    if (token.empty() || token.starts_with('+')) {
        return false;
    }
    // A leading zero on the magnitude is out of grammar; the negative zero
    // alone stays valid.
    if (token.size() > 1 &&
        (token.starts_with('0') || (token.starts_with("-0") && token.size() > 2))) {
        return false;
    }
    // The token window is the entire remainder; its iterators bound the
    // conversion without pointer arithmetic.
    const char* begin = token.begin();
    const char* end = token.end();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

/// Parses one scalar token as a finite double. Rejects empty tokens,
/// leading plus signs, leading dots, trailing content, and non finite
/// values.
[[nodiscard]] bool parse_finite_double(std::string_view token, double& value) noexcept {
    if (token.empty() || token.starts_with('+') || token.starts_with('.') ||
        token.starts_with("-.")) {
        return false;
    }
    // The token window is the entire remainder; its iterators bound the
    // conversion without pointer arithmetic.
    const char* begin = token.begin();
    const char* end = token.end();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end && std::isfinite(value);
}

/// Returns the first character position after the last non whitespace
/// character of the line.
[[nodiscard]] std::string_view trim(std::string_view text) noexcept {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.remove_suffix(1);
    }
    return text;
}

/// Removes one trailing comment from a value or header line. Comments
/// start at the first '#' outside a quoted string.
[[nodiscard]] bool strip_comment(std::string_view& text) noexcept {
    bool inside_string = false;
    // The loop condition bounds the index before every read.
    for (std::size_t index = 0; index < text.size(); ++index) {
        const char character =
            text[index]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (character == '"') {
            inside_string = !inside_string;
        } else if (character == '\\' && inside_string) {
            ++index;
        } else if (character == '#' && !inside_string) {
            text = text.substr(0, index);
            return true;
        }
    }
    return !inside_string;
}

/// Parses a quoted string with the escapes \\, \", \n, and \t. Any other
/// escape is rejected, and so is an unescaped quote inside the string: the
/// first unescaped quote must close the token, which rejects the one line
/// remains of multi line string syntax. The token must be the entire
/// remainder.
[[nodiscard]] core::Result<std::string> parse_string(std::string_view token) {
    std::string value;
    if (token.size() < 2 || token.front() != '"' || token.back() != '"') {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION, "Expected a quoted string."));
    }
    std::size_t index = 1;
    // The loop condition bounds the index before every read of the string
    // body and of the escape pair.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (index + 1 < token.size()) {
        const char character = token[index];
        if (character == '"') {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                "A string contains an unescaped quote; only the four documented escapes are "
                "supported."));
        }
        if (character != '\\') {
            // TOML 1.0 permits the tab character inside a basic string
            // and requires every other control character, including the
            // delete character U+007F, to be escaped; the four documented
            // escapes cannot express any other one, so its raw form is
            // rejected.
            const unsigned code_point = static_cast<unsigned char>(character);
            if ((code_point < CONTROL_LIMIT && character != '\t') ||
                code_point == DELETE_CHARACTER) {
                return std::unexpected(core::make_error(
                    core::ErrorCode::INVALID_CONFIGURATION,
                    "A string contains a control character; only the tab character may "
                    "appear raw, and the other control characters have no documented "
                    "escape."));
            }
            value.push_back(character);
            ++index;
            continue;
        }
        if (index + 2 >= token.size()) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                "A string ends with an incomplete escape sequence or is not closed."));
        }
        const char escaped = token[index + 1];
        switch (escaped) {
        case '\\':
            value.push_back('\\');
            break;
        case '"':
            value.push_back('"');
            break;
        case 'n':
            value.push_back('\n');
            break;
        case 't':
            value.push_back('\t');
            break;
        default:
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                 std::format("The escape sequence '\\{}' is not supported by the "
                                             "configuration schema.",
                                             escaped)));
        }
        index += 2;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return value;
}

/// Parses an array of three finite numbers, written as [a, b, c], into a
/// vector value without intermediate heap storage.
[[nodiscard]] core::Result<math::Vec3> parse_vec3(std::string_view token) {
    if (token.size() < 2 || token.front() != '[' || token.back() != ']') {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             "Expected an array of three numbers in square brackets."));
    }
    const std::string_view content = token.substr(1, token.size() - 2);
    std::size_t element_begin = 0;
    std::size_t element_count = 0;
    std::array<double, 3> components = {0.0, 0.0, 0.0};
    bool seen_element = false;
    for (std::size_t index = 0; index <= content.size(); ++index) {
        // The loop condition bounds the index; content.size() itself is not
        // read because the equality is tested first.
        // The equality is tested first, so content.size() is never read.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        const bool at_separator = index == content.size() || content[index] == ',';
        if (!at_separator) {
            continue;
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        const std::string_view element = trim(content.substr(element_begin, index - element_begin));
        if (element.empty()) {
            if (!seen_element && index == content.size()) {
                break;
            }
            return std::unexpected(core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                    "The array contains an empty element."));
        }
        double value = 0.0;
        if (!parse_finite_double(element, value)) {
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                 std::format("'{}' is not a finite number.", element)));
        }
        // Elements beyond the third are parsed and counted so the error
        // names the true element count; only the first three are stored,
        // and the guard bounds the array index.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (element_count < 3) {
            components[element_count] = value;
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        ++element_count;
        element_begin = index + 1;
        seen_element = true;
    }
    if (element_count != 3) {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_CONFIGURATION,
            std::format("Expected an array of three numbers, found {} elements.", element_count)));
    }
    return math::Vec3{std::get<0>(components), std::get<1>(components), std::get<2>(components)};
}

/// Reports an unknown key with the list of allowed keys for the section.
[[nodiscard]] core::Error unknown_key_error(std::string_view section, std::string_view key,
                                            std::string_view allowed) {
    return core::make_error(
        core::ErrorCode::INVALID_CONFIGURATION,
        std::format("Key '{}' is not defined for {}{}.", key, section, allowed));
}

/// Tracks which required keys one [[bodies]] entry has supplied. A body
/// entry with a missing key must be rejected rather than silently carrying
/// the default value, as required by GENESIS section 9.3.
struct BodyKeyPresence {
    bool mass{false};
    bool position{false};
    bool velocity{false};
};

/// The mutable configuration under construction.
struct ConfigBuilder {
    std::optional<std::string> schema_version;
    std::optional<std::string> experiment_name;
    std::optional<std::string> model;

    std::optional<std::string> units_system;
    std::optional<double> mass_scale;
    std::optional<double> length_scale;
    std::optional<double> time_scale;

    std::optional<double> gravitational_constant;
    std::optional<double> softening_length;

    std::optional<std::string> solver_method;
    std::optional<double> time_step;
    std::optional<double> duration;

    std::optional<std::int64_t> trajectory_interval;
    std::optional<std::int64_t> diagnostics_interval;
    std::optional<std::string> output_format;

    std::optional<std::string> backend;
    std::optional<std::string> precision;
    std::optional<std::int64_t> threads;

    std::optional<std::int64_t> max_bodies;
    std::optional<std::int64_t> max_steps;
    std::optional<std::int64_t> max_output_samples;
    std::optional<std::int64_t> max_output_file_bytes;
    std::optional<double> max_wall_clock_seconds;

    std::vector<physics::gravity::Body> bodies;
    std::vector<BodyKeyPresence> body_keys;
};

/// Renders the allowed key list of one table for error messages.
template <std::size_t Count>
[[nodiscard]] std::string allowed_keys(const std::array<const char*, Count>& keys) {
    std::string text{" Allowed keys: "};
    for (std::size_t index = 0; index < Count; ++index) {
        if (index > 0) {
            text += ", ";
        }
        // The loop condition bounds the index.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        text += keys[index];
        // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    }
    return text;
}

} // namespace

/// Samples recorded by a run for one interval: the initial sample, one
/// sample per interval, and the final step when it does not land on the
/// interval. The contract is documented with the declaration in the
/// configuration header.
[[nodiscard]] std::uint64_t sample_count(std::uint64_t steps, std::uint64_t interval) noexcept {
    const std::uint64_t periodic = steps / interval;
    const std::uint64_t extra = (steps % interval != 0 && steps > 0) ? 1 : 0;
    return 1 + periodic + extra;
}

// The schema table dispatch maps every documented key to its rule in one
// place; the measured complexity reflects the documented schema, and
// splitting it would obscure the mapping.
core::Result<ExperimentConfig>
parse_experiment_config(std::string_view text) // NOLINT(readability-function-cognitive-complexity)
{
    if (!detail::is_valid_utf8(text)) {
        return std::unexpected(core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                "The configuration is not valid UTF-8 text."));
    }

    ConfigBuilder builder;
    Section section = Section::ROOT;
    std::unordered_set<std::string_view> seen_tables;
    std::unordered_set<std::string> seen_keys;

    std::vector<std::string_view> lines;
    {
        std::size_t line_begin = 0;
        for (std::size_t index = 0; index <= text.size(); ++index) {
            // The loop condition bounds the index; text.size() itself is
            // not read because the equality is tested first.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            if (index == text.size() || text[index] == '\n') {
                std::string_view line = text.substr(line_begin, index - line_begin);
                if (!line.empty() && line.back() == '\r') {
                    line.remove_suffix(1);
                }
                lines.push_back(line);
                // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                line_begin = index + 1;
            }
        }
    }

    const auto line_error = [](std::size_t line_number, core::Error error) {
        error.message = std::format("Line {}: {}", line_number, error.message);
        return std::unexpected(std::move(error));
    };

    // The schema version gates the whole parse, as recorded in ADR-008: a
    // file that declares an unsupported schema version is rejected by that
    // value alone, before any other content is examined, so a future
    // schema is never rejected for its new syntax first. Only a well
    // formed root level schema_version line is considered here; a line
    // that fails comment stripping or string parsing is skipped, and the
    // scan continues to a later well formed declaration, because the
    // gate must hold whatever else the file contains. Every skipped line
    // remains the business of the full parse below.
    {
        bool in_root_section = true;
        for (const std::string_view raw_line : lines) {
            std::string_view version_line = trim(raw_line);
            if (version_line.empty() || version_line.starts_with('#')) {
                continue;
            }
            if (!strip_comment(version_line)) {
                continue;
            }
            version_line = trim(version_line);
            if (version_line.empty()) {
                continue;
            }
            if (version_line.starts_with('[')) {
                in_root_section = false;
                continue;
            }
            if (!in_root_section) {
                continue;
            }
            const std::size_t assignment = version_line.find('=');
            if (assignment == std::string_view::npos) {
                continue;
            }
            const std::string_view key = trim(version_line.substr(0, assignment));
            if (key != "schema_version") {
                continue;
            }
            const std::string_view value = trim(version_line.substr(assignment + 1));
            const core::Result<std::string> declared_version = parse_string(value);
            if (!declared_version.has_value()) {
                continue;
            }
            if (*declared_version != core::CONFIG_SCHEMA_VERSION) {
                return std::unexpected(core::make_error(
                    core::ErrorCode::UNSUPPORTED_SCHEMA,
                    std::format("The configuration declares schema version '{}' but this "
                                "software supports only '{}'.",
                                *declared_version, core::CONFIG_SCHEMA_VERSION)));
            }
            break;
        }
    }

    for (std::size_t line_index = 0; line_index < lines.size(); ++line_index) {
        const std::size_t line_number = line_index + 1;
        // The loop index is bounded by lines.size(); the line number is
        // one based for the error messages.
        std::string_view line = trim(
            lines
                [line_index]); // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        if (!strip_comment(line)) {
            return line_error(line_number, core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                            "A quoted string is not closed."));
        }
        line = trim(line);
        if (line.empty()) {
            continue;
        }

        if (line.starts_with("[[")) {
            if (line != "[[bodies]]") {
                return line_error(
                    line_number,
                    core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                     std::format("'{}' is not a table array defined by the "
                                                 "configuration schema.",
                                                 line)));
            }
            section = Section::BODIES;
            builder.bodies.emplace_back();
            builder.body_keys.emplace_back();
            continue;
        }
        if (line.starts_with('[')) {
            if (!line.ends_with(']')) {
                return line_error(line_number,
                                  core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                   "A table header is not closed with ']'."));
            }
            const std::string_view name = line.substr(1, line.size() - 2);
            if (!seen_tables.insert(name).second) {
                return line_error(
                    line_number,
                    core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                     std::format("Table '[{}]' is defined twice.", name)));
            }
            if (name == "units") {
                section = Section::UNITS;
            } else if (name == "model.parameters") {
                section = Section::MODEL_PARAMETERS;
            } else if (name == "solver") {
                section = Section::SOLVER;
            } else if (name == "output") {
                section = Section::OUTPUT;
            } else if (name == "execution") {
                section = Section::EXECUTION;
            } else if (name == "limits") {
                section = Section::LIMITS;
            } else {
                return line_error(line_number,
                                  core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                   std::format("'{}' is not a table defined by the "
                                                               "configuration schema.",
                                                               name)));
            }
            continue;
        }

        const std::size_t assignment = line.find('=');
        if (assignment == std::string_view::npos) {
            return line_error(line_number, core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                            "Expected 'key = value'."));
        }
        const std::string_view key = trim(line.substr(0, assignment));
        const std::string_view value = trim(line.substr(assignment + 1));
        if (key.empty()) {
            return line_error(line_number, core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                            "The key is empty."));
        }
        {
            bool key_is_valid = !key.empty();
            for (const char character : key) {
                const bool allowed = (character >= 'a' && character <= 'z') ||
                                     (character >= 'A' && character <= 'Z') ||
                                     (character >= '0' && character <= '9') || character == '_' ||
                                     character == '-';
                if (!allowed) {
                    key_is_valid = false;
                    break;
                }
            }
            if (!key_is_valid) {
                return line_error(line_number,
                                  core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                   std::format("'{}' is not a bare key.", key)));
            }
        }

        const auto reject_duplicate = [&](std::string_view table_name,
                                          std::size_t entry_index = 0) -> core::VoidResult {
            std::string qualified = std::format("{}[{}].{}", table_name, entry_index, key);
            if (!seen_keys.insert(std::move(qualified)).second) {
                return std::unexpected(
                    core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                     std::format("Key '{}' is assigned twice in its table.", key)));
            }
            return core::VoidResult{};
        };

        switch (section) {
        case Section::ROOT: {
            if (auto duplicate = reject_duplicate("root"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            if (key == "schema_version") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.schema_version = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else if (key == "experiment_name") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.experiment_name = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else if (key == "model") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.model = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else {
                static constexpr std::array<const char*, 3> ROOT_KEYS = {
                    "schema_version", "experiment_name", "model"};
                return line_error(line_number, unknown_key_error("the configuration root", key,
                                                                 allowed_keys(ROOT_KEYS)));
            }
            break;
        }
        case Section::UNITS: {
            if (auto duplicate = reject_duplicate("units"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            if (key == "system") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.units_system = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else if (key == "mass_scale") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.mass_scale = number;
            } else if (key == "length_scale") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.length_scale = number;
            } else if (key == "time_scale") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.time_scale = number;
            } else {
                static constexpr std::array<const char*, 4> UNITS_KEYS = {
                    "system", "mass_scale", "length_scale", "time_scale"};
                return line_error(line_number, unknown_key_error("the units table", key,
                                                                 allowed_keys(UNITS_KEYS)));
            }
            break;
        }
        case Section::MODEL_PARAMETERS: {
            if (auto duplicate = reject_duplicate("model.parameters"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            if (key == "gravitational_constant") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.gravitational_constant = number;
            } else if (key == "softening_length") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.softening_length = number;
            } else {
                static constexpr std::array<const char*, 2> PARAMETER_KEYS = {
                    "gravitational_constant", "softening_length"};
                return line_error(line_number, unknown_key_error("the model parameters table", key,
                                                                 allowed_keys(PARAMETER_KEYS)));
            }
            break;
        }
        case Section::SOLVER: {
            if (auto duplicate = reject_duplicate("solver"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            if (key == "method") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.solver_method = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else if (key == "time_step") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.time_step = number;
            } else if (key == "duration") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.duration = number;
            } else {
                static constexpr std::array<const char*, 3> SOLVER_KEYS = {"method", "time_step",
                                                                           "duration"};
                return line_error(line_number, unknown_key_error("the solver table", key,
                                                                 allowed_keys(SOLVER_KEYS)));
            }
            break;
        }
        case Section::OUTPUT: {
            if (auto duplicate = reject_duplicate("output"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            std::int64_t number = 0;
            if (key == "trajectory_interval" || key == "diagnostics_interval") {
                if (!parse_integer(value, number)) {
                    return line_error(
                        line_number,
                        core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                         std::format("'{}' is not an integer.", value)));
                }
                if (key == "trajectory_interval") {
                    builder.trajectory_interval = number;
                } else {
                    builder.diagnostics_interval = number;
                }
            } else if (key == "format") {
                if (auto result = parse_string(value); result.has_value()) {
                    builder.output_format = std::move(*result);
                } else {
                    return line_error(line_number, result.error());
                }
            } else {
                static constexpr std::array<const char*, 3> OUTPUT_KEYS = {
                    "trajectory_interval", "diagnostics_interval", "format"};
                return line_error(line_number, unknown_key_error("the output table", key,
                                                                 allowed_keys(OUTPUT_KEYS)));
            }
            break;
        }
        case Section::EXECUTION: {
            if (auto duplicate = reject_duplicate("execution"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            if (key == "backend" || key == "precision") {
                if (auto result = parse_string(value); result.has_value()) {
                    if (key == "backend") {
                        builder.backend = std::move(*result);
                    } else {
                        builder.precision = std::move(*result);
                    }
                } else {
                    return line_error(line_number, result.error());
                }
            } else if (key == "threads") {
                std::int64_t number = 0;
                if (!parse_integer(value, number)) {
                    return line_error(
                        line_number,
                        core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                         std::format("'{}' is not an integer.", value)));
                }
                builder.threads = number;
            } else {
                static constexpr std::array<const char*, 3> EXECUTION_KEYS = {
                    "backend", "precision", "threads"};
                return line_error(line_number, unknown_key_error("the execution table", key,
                                                                 allowed_keys(EXECUTION_KEYS)));
            }
            break;
        }
        case Section::LIMITS: {
            if (auto duplicate = reject_duplicate("limits"); !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            std::int64_t number = 0;
            if (key == "max_bodies" || key == "max_steps" || key == "max_output_samples" ||
                key == "max_output_file_bytes") {
                if (!parse_integer(value, number)) {
                    return line_error(
                        line_number,
                        core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                         std::format("'{}' is not an integer.", value)));
                }
                if (key == "max_bodies") {
                    builder.max_bodies = number;
                } else if (key == "max_steps") {
                    builder.max_steps = number;
                } else if (key == "max_output_samples") {
                    builder.max_output_samples = number;
                } else {
                    builder.max_output_file_bytes = number;
                }
            } else if (key == "max_wall_clock_seconds") {
                double seconds = 0.0;
                if (!parse_finite_double(value, seconds)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                builder.max_wall_clock_seconds = seconds;
            } else {
                static constexpr std::array<const char*, 5> LIMIT_KEYS = {
                    "max_bodies", "max_steps", "max_output_samples", "max_output_file_bytes",
                    "max_wall_clock_seconds"};
                return line_error(line_number, unknown_key_error("the limits table", key,
                                                                 allowed_keys(LIMIT_KEYS)));
            }
            break;
        }
        case Section::BODIES: {
            if (builder.bodies.empty()) {
                return line_error(line_number,
                                  core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                   "Body keys must follow a '[[bodies]]' header."));
            }
            if (auto duplicate = reject_duplicate("bodies", builder.bodies.size() - 1);
                !duplicate.has_value()) {
                return line_error(line_number, duplicate.error());
            }
            physics::gravity::Body& body = builder.bodies.back();
            BodyKeyPresence& presence = builder.body_keys.back();
            if (key == "mass") {
                double number = 0.0;
                if (!parse_finite_double(value, number)) {
                    return line_error(line_number,
                                      core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                       std::format("'{}' is not a finite "
                                                                   "number.",
                                                                   value)));
                }
                body.mass = number;
                presence.mass = true;
            } else if (key == "position" || key == "velocity") {
                auto result = parse_vec3(value);
                if (!result.has_value()) {
                    return line_error(line_number, result.error());
                }
                if (key == "position") {
                    body.position = *result;
                    presence.position = true;
                } else {
                    body.velocity = *result;
                    presence.velocity = true;
                }
            } else {
                static constexpr std::array<const char*, 3> BODY_KEYS = {"mass", "position",
                                                                         "velocity"};
                return line_error(line_number, unknown_key_error("a bodies table entry", key,
                                                                 allowed_keys(BODY_KEYS)));
            }
            break;
        }
        }
    }

    // Presence and schema level validation.
    const auto require = [](const auto& field, std::string_view name) -> core::VoidResult {
        if (!field.has_value()) {
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                 std::format("Required key '{}' is missing.", name)));
        }
        return core::VoidResult{};
    };

    if (auto check = require(builder.schema_version, "schema_version"); !check) {
        return std::unexpected(check.error());
    }
    if (*builder.schema_version != core::CONFIG_SCHEMA_VERSION) {
        return std::unexpected(
            core::make_error(core::ErrorCode::UNSUPPORTED_SCHEMA,
                             std::format("The configuration declares schema version '{}' but this "
                                         "software supports only '{}'.",
                                         *builder.schema_version, core::CONFIG_SCHEMA_VERSION)));
    }
    if (auto check = require(builder.experiment_name, "experiment_name"); !check) {
        return std::unexpected(check.error());
    }
    if (builder.experiment_name->empty()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             "The experiment name must not be an empty string."));
    }
    if (auto check = require(builder.model, "model"); !check) {
        return std::unexpected(check.error());
    }
    if (*builder.model != core::GRAVITY_MODEL_ID) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             std::format("Unknown model '{}'; this software implements only '{}'.",
                                         *builder.model, core::GRAVITY_MODEL_ID)));
    }

    // Units.
    if (auto check = require(builder.units_system, "units.system"); !check) {
        return std::unexpected(check.error());
    }
    units::SystemKind system_kind{};
    if (!units::parse_system_kind(*builder.units_system, system_kind)) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             std::format("Unknown unit system '{}'; expected 'si' or 'normalized'.",
                                         *builder.units_system)));
    }
    units::UnitConvention convention = units::si_convention();
    if (system_kind == units::SystemKind::NORMALIZED) {
        if (auto check = require(builder.mass_scale, "units.mass_scale"); !check) {
            return std::unexpected(check.error());
        }
        if (auto check = require(builder.length_scale, "units.length_scale"); !check) {
            return std::unexpected(check.error());
        }
        if (auto check = require(builder.time_scale, "units.time_scale"); !check) {
            return std::unexpected(check.error());
        }
        convention = units::UnitConvention{system_kind, *builder.mass_scale, *builder.length_scale,
                                           *builder.time_scale};
    } else if (builder.mass_scale.has_value() || builder.length_scale.has_value() ||
               builder.time_scale.has_value()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             "Unit scales are defined only for normalized units."));
    }
    if (auto check = units::validate_convention(convention); !check) {
        return std::unexpected(check.error());
    }

    // Model parameters.
    if (auto check = require(builder.gravitational_constant, "model.parameters."
                                                             "gravitational_constant");
        !check) {
        return std::unexpected(check.error());
    }
    const double softening = builder.softening_length.value_or(0.0);
    const physics::gravity::GravityParameters parameters{*builder.gravitational_constant,
                                                         softening};
    if (auto check = physics::gravity::validate_parameters(parameters); !check) {
        return std::unexpected(check.error());
    }

    // Solver.
    numerical::IntegratorKind method = numerical::IntegratorKind::VELOCITY_VERLET;
    if (builder.solver_method.has_value()) {
        if (!numerical::parse_integrator_kind(*builder.solver_method, method)) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                std::format("Unknown solver method '{}'; expected velocity_verlet, "
                            "semi_implicit_euler, or explicit_euler.",
                            *builder.solver_method)));
        }
    }
    if (auto check = require(builder.time_step, "solver.time_step"); !check) {
        return std::unexpected(check.error());
    }
    if (!std::isfinite(*builder.time_step) || *builder.time_step <= 0.0) {
        return std::unexpected(core::make_error(core::ErrorCode::INVALID_INPUT,
                                                "The time step must be finite and positive."));
    }
    if (auto check = require(builder.duration, "solver.duration"); !check) {
        return std::unexpected(check.error());
    }
    if (!std::isfinite(*builder.duration) || *builder.duration < 0.0) {
        return std::unexpected(core::make_error(core::ErrorCode::INVALID_INPUT,
                                                "The duration must be finite and not negative."));
    }

    // Output and execution.
    const std::string output_format = builder.output_format.value_or("json");
    if (output_format != "json") {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_CONFIGURATION,
            std::format("Unknown output format '{}'; this software writes only 'json'.",
                        output_format)));
    }
    const std::string backend = builder.backend.value_or("cpu");
    if (backend != "cpu") {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_CONFIGURATION,
            std::format("Unknown execution backend '{}'; this software implements only "
                        "the serial 'cpu' backend.",
                        backend)));
    }
    const std::string precision = builder.precision.value_or("float64");
    if (precision != "float64") {
        return std::unexpected(
            core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                             std::format("Unknown precision '{}'; this software implements only "
                                         "'float64' state.",
                                         precision)));
    }
    const std::int64_t threads = builder.threads.value_or(1);
    if (threads != 1) {
        return std::unexpected(core::make_error(
            core::ErrorCode::INVALID_CONFIGURATION,
            "The serial execution layer of this software supports one thread only."));
    }

    const auto checked_integer = [](std::int64_t value,
                                    std::string_view name) -> core::Result<std::uint64_t> {
        if (value < 1) {
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                 std::format("The value of '{}' must be at least 1.", name)));
        }
        const auto magnitude = static_cast<std::uint64_t>(value);
        if (magnitude > MAX_SCHEMA_INTEGER) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                std::format("The value of '{}' must be at most {}.", name, MAX_SCHEMA_INTEGER)));
        }
        return magnitude;
    };

    const auto interval_result =
        checked_integer(builder.trajectory_interval.value_or(1), "output.trajectory_interval");
    if (!interval_result.has_value()) {
        return std::unexpected(interval_result.error());
    }
    const std::uint64_t trajectory_interval = *interval_result;

    const auto diagnostics_interval_result =
        checked_integer(builder.diagnostics_interval.value_or(1), "output.diagnostics_interval");
    if (!diagnostics_interval_result.has_value()) {
        return std::unexpected(diagnostics_interval_result.error());
    }
    const std::uint64_t diagnostics_interval = *diagnostics_interval_result;

    // Resource limits.
    ResourceLimits limits = default_resource_limits();
    if (builder.max_bodies.has_value()) {
        const auto result = checked_integer(*builder.max_bodies, "limits.max_bodies");
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }
        limits.max_bodies = *result;
    }
    if (builder.max_steps.has_value()) {
        const auto result = checked_integer(*builder.max_steps, "limits.max_steps");
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }
        limits.max_steps = *result;
    }
    if (builder.max_output_samples.has_value()) {
        const auto result =
            checked_integer(*builder.max_output_samples, "limits.max_output_samples");
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }
        limits.max_output_samples = *result;
    }
    if (builder.max_output_file_bytes.has_value()) {
        const auto result =
            checked_integer(*builder.max_output_file_bytes, "limits.max_output_file_bytes");
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }
        limits.max_output_file_bytes = *result;
    }
    if (builder.max_wall_clock_seconds.has_value()) {
        const double seconds = *builder.max_wall_clock_seconds;
        if (!std::isfinite(seconds) || seconds <= 0.0) {
            return std::unexpected(
                core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                 "The value of 'limits.max_wall_clock_seconds' must be finite and "
                                 "positive."));
        }
        limits.max_wall_clock_seconds = seconds;
    }

    // Bodies.
    if (builder.bodies.empty()) {
        return std::unexpected(core::make_error(core::ErrorCode::INVALID_CONFIGURATION,
                                                "At least one '[[bodies]]' entry is required."));
    }
    // Every body entry must name its three required keys; a missing value
    // is never silently replaced with the default (GENESIS section 9.3).
    for (std::size_t index = 0; index < builder.bodies.size(); ++index) {
        // The two vectors grow together, so the loop bound covers both.
        const BodyKeyPresence& presence =
            builder.body_keys
                [index]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (!presence.mass) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                std::format("Body {} is missing its required key 'mass'.", index)));
        }
        if (!presence.position) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                std::format("Body {} is missing its required key 'position'.", index)));
        }
        if (!presence.velocity) {
            return std::unexpected(core::make_error(
                core::ErrorCode::INVALID_CONFIGURATION,
                std::format("Body {} is missing its required key 'velocity'.", index)));
        }
    }
    if (auto check = physics::gravity::validate_bodies(builder.bodies); !check) {
        return std::unexpected(check.error());
    }
    if (builder.bodies.size() > limits.max_bodies) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The system has {} bodies but the configured body limit is {}.",
                        builder.bodies.size(), limits.max_bodies)));
    }

    // Run plan and derived limits.
    const core::Result<std::uint64_t> planned_steps =
        plan_steps(*builder.duration, *builder.time_step);
    if (!planned_steps.has_value()) {
        return std::unexpected(planned_steps.error());
    }
    if (*planned_steps > limits.max_steps) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The run plans {} steps but the configured step limit is {}.",
                        *planned_steps, limits.max_steps)));
    }
    const std::uint64_t planned_samples = sample_count(*planned_steps, trajectory_interval);
    if (planned_samples > limits.max_output_samples) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The run plans {} trajectory samples but the configured sample "
                        "limit is {}.",
                        planned_samples, limits.max_output_samples)));
    }
    const std::uint64_t planned_diagnostics_samples =
        sample_count(*planned_steps, diagnostics_interval);
    // The estimate bounds the serialized file and the in memory samples of
    // the run: every recorded byte stream and every stored sample fits
    // within the per sample bounds derived above, the two state records
    // fit within the per body state bound, and the fixed content and the
    // escaped user controlled name fit within the overhead.
    const double estimated_output_bytes =
        OUTPUT_OVERHEAD_BYTES +
        (static_cast<double>(builder.experiment_name->size()) * NAME_BYTES_PER_CHARACTER) +
        (static_cast<double>(planned_samples) *
         (TRAJECTORY_BYTES_PER_SAMPLE +
          (static_cast<double>(builder.bodies.size()) * TRAJECTORY_BYTES_PER_SAMPLE_BODY))) +
        (static_cast<double>(planned_diagnostics_samples) * DIAGNOSTIC_BYTES_PER_SAMPLE) +
        (static_cast<double>(builder.bodies.size()) * STATE_BYTES_PER_BODY);
    if (estimated_output_bytes > static_cast<double>(limits.max_output_file_bytes)) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The estimated output size is {:.0f} bytes but the configured "
                        "output size limit is {} bytes.",
                        estimated_output_bytes, limits.max_output_file_bytes)));
    }

    return ExperimentConfig{
        std::string{core::CONFIG_SCHEMA_VERSION},
        std::move(*builder.experiment_name),
        std::move(*builder.model),
        convention,
        parameters,
        method,
        *builder.time_step,
        *builder.duration,
        trajectory_interval,
        diagnostics_interval,
        output_format,
        backend,
        precision,
        static_cast<std::uint64_t>(threads),
        limits,
        std::move(builder.bodies),
        *planned_steps,
        planned_samples,
    };
}

} // namespace genesis::data
