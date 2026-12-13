// GENESIS data: experiment output serialization and loading.
//
// The JSON structure is documented in docs/user-guide/output-format.md.
// Loading validates structure, schema version, and value ranges before
// building the record, so untrusted files cannot drive unbounded
// allocation. Saving writes to a temporary file and renames it into place,
// which makes the final path a completion marker (GENESIS section 13.7).
//
// Loading uses an error accumulating reader: the first failure is
// remembered, later reads become no operations, and the caller receives
// the recorded error through the expected result type. No exceptions are
// used.

#include "genesis/data/output.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "genesis/core/error.hpp"
#include "genesis/core/version.hpp"
#include "genesis/data/config.hpp"
#include "genesis/math/vec3.hpp"
#include "genesis/numerical/integrators.hpp"
#include "genesis/physics/gravity/diagnostics.hpp"
#include "genesis/units/units.hpp"
#include "json_reader.hpp"
#include "json_writer.hpp"

namespace genesis::data {

namespace {

// --------------------------------------------------------------------------
// Serialization
// --------------------------------------------------------------------------

void write_body_records(detail::JsonWriter& writer, const BodyRecords& records) {
    writer.begin_object();
    writer.key("masses");
    writer.begin_array();
    for (const double mass : records.masses) {
        writer.number_value(mass);
    }
    writer.end_array();
    writer.key("positions");
    writer.begin_array();
    for (const math::Vec3& position : records.positions) {
        writer.begin_array();
        writer.number_value(position.x);
        writer.number_value(position.y);
        writer.number_value(position.z);
        writer.end_array();
    }
    writer.end_array();
    writer.key("velocities");
    writer.begin_array();
    for (const math::Vec3& velocity : records.velocities) {
        writer.begin_array();
        writer.number_value(velocity.x);
        writer.number_value(velocity.y);
        writer.number_value(velocity.z);
        writer.end_array();
    }
    writer.end_array();
    writer.end_object();
}

void write_diagnostics_sample(detail::JsonWriter& writer, const DiagnosticsSample& sample) {
    writer.begin_object();
    writer.key("step");
    writer.unsigned_value(sample.step);
    writer.key("time");
    writer.number_value(sample.time);
    writer.key("total_mass");
    writer.number_value(sample.snapshot.total_mass);
    writer.key("total_linear_momentum");
    writer.begin_array();
    writer.number_value(sample.snapshot.total_linear_momentum.x);
    writer.number_value(sample.snapshot.total_linear_momentum.y);
    writer.number_value(sample.snapshot.total_linear_momentum.z);
    writer.end_array();
    writer.key("total_angular_momentum");
    writer.begin_array();
    writer.number_value(sample.snapshot.total_angular_momentum.x);
    writer.number_value(sample.snapshot.total_angular_momentum.y);
    writer.number_value(sample.snapshot.total_angular_momentum.z);
    writer.end_array();
    writer.key("kinetic_energy");
    writer.number_value(sample.snapshot.kinetic_energy);
    writer.key("potential_energy");
    writer.number_value(sample.snapshot.potential_energy);
    writer.key("total_energy");
    writer.number_value(sample.snapshot.total_energy);
    if (sample.snapshot.min_pairwise_separation.has_value()) {
        writer.key("min_pairwise_separation");
        writer.number_value(*sample.snapshot.min_pairwise_separation);
    }
    writer.key("max_acceleration_magnitude");
    writer.number_value(sample.snapshot.max_acceleration_magnitude);
    writer.end_object();
}

std::string_view completion_id(CompletionKind kind) noexcept {
    switch (kind) {
    case CompletionKind::COMPLETED:
        return "completed";
    case CompletionKind::NUMERICAL_FAILURE:
        return "numerical_failure";
    case CompletionKind::RESOURCE_LIMIT_REACHED:
        return "resource_limit_reached";
    }
    return "completed";
}

bool parse_completion_id(std::string_view text, CompletionKind& kind) noexcept {
    if (text == "completed") {
        kind = CompletionKind::COMPLETED;
    } else if (text == "numerical_failure") {
        kind = CompletionKind::NUMERICAL_FAILURE;
    } else if (text == "resource_limit_reached") {
        kind = CompletionKind::RESOURCE_LIMIT_REACHED;
    } else {
        return false;
    }
    return true;
}

} // namespace

std::string_view completion_status_id(CompletionKind kind) noexcept {
    return completion_id(kind);
}

namespace {

// --------------------------------------------------------------------------
// Loading
// --------------------------------------------------------------------------

/// An empty object used as a stand in once an error has been recorded. The
/// default constructed value is already an object with no members.
const detail::JsonValue& empty_object() noexcept {
    static const detail::JsonValue EMPTY_OBJECT{};
    return EMPTY_OBJECT;
}

/// Reads one record from the parsed document, remembering the first error.
/// After a failure every read is a no operation, so the call sites stay
/// flat and no exception is needed for expected failures.
class RecordReader {
public:
    [[nodiscard]] bool ok() const noexcept { return !error_.has_value(); }
    [[nodiscard]] core::Error take_error() noexcept {
        if (!error_.has_value()) {
            return core::make_error(core::ErrorCode::INTERNAL_ERROR,
                                    "The reader recorded no error.");
        }
        return std::move(*error_);
    }

    const detail::JsonValue& object(const detail::JsonValue& parent, std::string_view name) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != detail::JsonValue::Kind::OBJECT) {
            fail_not_object(name);
            return empty_object();
        }
        return *value;
    }

    const detail::JsonValue& array(const detail::JsonValue& parent, std::string_view name) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != detail::JsonValue::Kind::ARRAY) {
            if (ok()) {
                error_ = core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                          std::format("The output record is invalid: "
                                                      "key '{}' is missing or is not an "
                                                      "array.",
                                                      name));
            }
            return empty_object();
        }
        return *value;
    }

    std::string text(const detail::JsonValue& parent, std::string_view name) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != detail::JsonValue::Kind::STRING) {
            fail_not_object(name);
            return {};
        }
        return value->string_value;
    }

    double number(const detail::JsonValue& parent, std::string_view name) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != detail::JsonValue::Kind::NUMBER ||
            !std::isfinite(value->number_value)) {
            fail_not_object(name);
            return 0.0;
        }
        return value->number_value;
    }

    std::uint64_t count(const detail::JsonValue& parent, std::string_view name) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != detail::JsonValue::Kind::NUMBER ||
            value->number_value < 0.0 ||
            value->number_value > static_cast<double>(MAX_SCHEMA_INTEGER) ||
            value->number_value != std::trunc(value->number_value)) {
            fail_not_object(name);
            return 0;
        }
        return static_cast<std::uint64_t>(value->number_value);
    }

    /// Validates the presence and the type of one member without
    /// retaining its value. The members the writer records for
    /// inspection alone are checked this way, so a file the loader
    /// accepts is a complete record of the documented format.
    void require_member(const detail::JsonValue& parent, std::string_view name,
                        detail::JsonValue::Kind kind) {
        const detail::JsonValue* value = find(parent, name);
        if (value == nullptr || value->kind != kind) {
            fail_not_object(name);
        }
    }

    /// Reads one array node as a vector of exactly three finite numbers.
    math::Vec3 vector3(const detail::JsonValue& node) {
        math::Vec3 result{};
        if (!ok() || node.kind != detail::JsonValue::Kind::ARRAY || node.array.size() != 3) {
            fail_not_object("a three number vector");
            return result;
        }
        // The size check above bounds the three component reads.
        std::array<double, 3> components = {0.0, 0.0, 0.0};
        for (std::size_t component = 0; component < components.size(); ++component) {
            // The loop bound is the checked array length, and the size
            // check above bounds the component reads.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            const detail::JsonValue& element = node.array[component];
            if (element.kind != detail::JsonValue::Kind::NUMBER ||
                !std::isfinite(element.number_value)) {
                fail_not_object("a three number vector");
                return result;
            }
            components[component] = element.number_value;
            // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index,cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
        result.x = std::get<0>(components);
        result.y = std::get<1>(components);
        result.z = std::get<2>(components);
        return result;
    }

private:
    [[nodiscard]] const detail::JsonValue* find(const detail::JsonValue& parent,
                                                std::string_view name) const {
        if (!ok()) {
            return nullptr;
        }
        return parent.find(name);
    }

    void fail_not_object(std::string_view name) {
        if (ok()) {
            error_ = core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                      std::format("The output record is invalid: key "
                                                  "'{}' is missing or has an unexpected "
                                                  "type.",
                                                  name));
        }
    }

    std::optional<core::Error> error_;
};

[[nodiscard]] core::Result<std::string> read_file(std::string_view path, std::uint64_t max_bytes) {
    std::error_code size_error;
    const std::uintmax_t size = std::filesystem::file_size(std::string{path}, size_error);
    if (size_error) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The file '{}' cannot be accessed.", path)));
    }
    if (size > max_bytes) {
        return std::unexpected(core::make_error(
            core::ErrorCode::RESOURCE_LIMIT_EXCEEDED,
            std::format("The file '{}' holds {} bytes, above the accepted limit of {} "
                        "bytes.",
                        path, static_cast<std::uint64_t>(size), max_bytes)));
    }
    std::ifstream file{std::string{path}, std::ios::binary};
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

} // namespace

std::string serialize_experiment_output(const ExperimentOutput& record) {
    detail::JsonWriter writer;
    writer.begin_object();

    writer.key("schema_version");
    writer.string_value(record.schema_version);

    writer.key("experiment");
    writer.begin_object();
    writer.key("name");
    writer.string_value(record.experiment_name);
    writer.key("model");
    writer.string_value(record.model);
    writer.key("model_version");
    writer.string_value(record.model_version);
    writer.key("software_version");
    writer.string_value(record.software_version);
    writer.key("build");
    writer.begin_object();
    writer.key("compiler");
    writer.string_value(record.build.compiler);
    writer.key("compiler_version");
    writer.string_value(record.build.compiler_version);
    writer.key("operating_system");
    writer.string_value(record.build.operating_system);
    writer.key("target_processor");
    writer.string_value(record.build.target_processor);
    writer.key("executing_processor");
    writer.string_value(record.build.executing_processor);
    writer.key("git_commit");
    writer.string_value(record.build.git_commit);
    writer.key("build_type");
    writer.string_value(record.build.build_type);
    writer.end_object();
    writer.key("units");
    writer.begin_object();
    writer.key("system");
    writer.string_value(record.unit_convention.kind == units::SystemKind::SI ? "si" : "normalized");
    writer.key("mass_scale");
    writer.number_value(record.unit_convention.mass_scale);
    writer.key("length_scale");
    writer.number_value(record.unit_convention.length_scale);
    writer.key("time_scale");
    writer.number_value(record.unit_convention.time_scale);
    writer.key("labels");
    writer.begin_object();
    writer.key("mass");
    writer.string_value(units::mass_label(record.unit_convention.kind));
    writer.key("length");
    writer.string_value(units::length_label(record.unit_convention.kind));
    writer.key("time");
    writer.string_value(units::time_label(record.unit_convention.kind));
    writer.key("energy");
    writer.string_value(units::energy_label(record.unit_convention.kind));
    writer.key("momentum");
    writer.string_value(units::momentum_label(record.unit_convention.kind));
    writer.key("angular_momentum");
    writer.string_value(units::angular_momentum_label(record.unit_convention.kind));
    writer.key("acceleration");
    writer.string_value(units::acceleration_label(record.unit_convention.kind));
    writer.end_object();
    writer.end_object();
    writer.key("model_parameters");
    writer.begin_object();
    writer.key("gravitational_constant");
    writer.number_value(record.model_parameters.gravitational_constant);
    writer.key("softening_length");
    writer.number_value(record.model_parameters.softening_length);
    writer.end_object();
    writer.key("solver");
    writer.begin_object();
    writer.key("method");
    writer.string_value(numerical::integrator_name(record.solver_method));
    writer.key("time_step");
    writer.number_value(record.time_step);
    writer.key("duration_requested");
    writer.number_value(record.requested_duration);
    writer.key("steps_planned");
    writer.unsigned_value(record.planned_steps);
    writer.key("properties");
    writer.begin_object();
    const numerical::IntegratorProperties properties =
        numerical::integrator_properties(record.solver_method);
    writer.key("order");
    writer.unsigned_value(static_cast<std::uint64_t>(properties.order));
    writer.key("fixed_step");
    writer.string_value(properties.fixed_step ? "true" : "false");
    writer.key("symplectic");
    writer.string_value(properties.symplectic ? "true" : "false");
    writer.key("time_reversible");
    writer.string_value(properties.time_reversible ? "true" : "false");
    writer.key("explicit_method");
    writer.string_value(properties.explicit_method ? "true" : "false");
    writer.key("has_local_error_estimate");
    writer.string_value(properties.has_local_error_estimate ? "true" : "false");
    writer.key("problem_class");
    writer.string_value(properties.problem_class);
    writer.key("limitations");
    writer.string_value(properties.limitations);
    writer.end_object();
    writer.end_object();
    writer.key("execution");
    writer.begin_object();
    writer.key("backend");
    writer.string_value(record.backend);
    writer.key("threads");
    writer.unsigned_value(record.threads);
    writer.key("precision");
    writer.string_value(record.precision);
    writer.end_object();
    writer.key("provenance");
    writer.begin_object();
    writer.key("input_checksum");
    writer.string_value(record.input_checksum);
    writer.key("checksum_algorithm");
    writer.string_value(record.checksum_algorithm);
    writer.key("start_timestamp");
    writer.string_value(record.start_timestamp);
    writer.key("end_timestamp");
    writer.string_value(record.end_timestamp);
    writer.key("reproducibility_target");
    writer.string_value(record.reproducibility_target);
    writer.key("reduction_policy");
    writer.string_value(record.reduction_policy);
    writer.key("floating_point_flags");
    writer.string_value(record.floating_point_flags);
    writer.key("completion_status");
    writer.string_value(completion_id(record.completion.kind));
    writer.key("completion_detail");
    writer.string_value(record.completion.detail);
    writer.end_object();
    writer.key("resource_limits");
    writer.begin_object();
    writer.key("max_bodies");
    writer.unsigned_value(record.limits.max_bodies);
    writer.key("max_steps");
    writer.unsigned_value(record.limits.max_steps);
    writer.key("max_output_samples");
    writer.unsigned_value(record.limits.max_output_samples);
    writer.key("max_wall_clock_seconds");
    writer.number_value(record.limits.max_wall_clock_seconds);
    writer.key("max_output_file_bytes");
    writer.unsigned_value(record.limits.max_output_file_bytes);
    writer.end_object();
    writer.key("diagnostics_definitions");
    writer.begin_array();
    for (const physics::gravity::DiagnosticDefinition& definition :
         physics::gravity::diagnostic_definitions()) {
        writer.begin_object();
        writer.key("name");
        writer.string_value(definition.name);
        writer.key("formula");
        writer.string_value(definition.formula);
        writer.key("assumptions");
        writer.string_value(definition.assumptions);
        writer.key("units");
        writer.string_value(
            physics::gravity::diagnostics_unit_label(definition.units, record.unit_convention));
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    writer.key("initial_state");
    write_body_records(writer, record.initial_state);
    if (record.final_state.has_value()) {
        writer.key("final_state");
        write_body_records(writer, *record.final_state);
    }
    writer.key("trajectory");
    writer.begin_object();
    writer.key("interval");
    writer.unsigned_value(record.trajectory_interval);
    writer.key("masses");
    writer.begin_array();
    for (const double mass : record.initial_state.masses) {
        writer.number_value(mass);
    }
    writer.end_array();
    writer.key("samples");
    writer.begin_array();
    for (const TrajectorySample& sample : record.trajectory) {
        writer.begin_object();
        writer.key("step");
        writer.unsigned_value(sample.step);
        writer.key("time");
        writer.number_value(sample.time);
        writer.key("positions");
        writer.begin_array();
        for (const math::Vec3& position : sample.positions) {
            writer.begin_array();
            writer.number_value(position.x);
            writer.number_value(position.y);
            writer.number_value(position.z);
            writer.end_array();
        }
        writer.end_array();
        writer.key("velocities");
        writer.begin_array();
        for (const math::Vec3& velocity : sample.velocities) {
            writer.begin_array();
            writer.number_value(velocity.x);
            writer.number_value(velocity.y);
            writer.number_value(velocity.z);
            writer.end_array();
        }
        writer.end_array();
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    writer.key("diagnostics");
    writer.begin_object();
    writer.key("interval");
    writer.unsigned_value(record.diagnostics_interval);
    writer.key("samples");
    writer.begin_array();
    for (const DiagnosticsSample& sample : record.diagnostics) {
        write_diagnostics_sample(writer, sample);
    }
    writer.end_array();
    writer.end_object();

    writer.key("run_statistics");
    writer.begin_object();
    writer.key("steps_executed");
    writer.unsigned_value(record.statistics.steps_executed);
    writer.key("end_time");
    writer.number_value(record.statistics.end_time);
    writer.key("wall_clock_seconds");
    writer.number_value(record.statistics.wall_clock_seconds);
    writer.key("force_evaluations");
    writer.unsigned_value(record.statistics.force_evaluations);
    writer.key("pair_interactions");
    writer.unsigned_value(record.statistics.pair_interactions);
    writer.end_object();

    writer.end_object();
    return writer.take();
}

core::VoidResult save_experiment_output(const ExperimentOutput& record, std::string_view path) {
    const std::string text = serialize_experiment_output(record);
    // The temporary path carries a unique monotonic clock reading so that
    // concurrent runs writing to the same output path do not share a
    // temporary file; the tick count needs no unit interpretation.
    const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string temporary_path = std::format("{}.tmp{}", path, tick);
    {
        std::ofstream file{temporary_path, std::ios::binary | std::ios::trunc};
        if (!file.is_open()) {
            return std::unexpected(
                core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                 std::format("The file '{}' cannot be created.", temporary_path)));
        }
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.flush();
        if (!file.good()) {
            std::error_code remove_error;
            std::filesystem::remove(temporary_path, remove_error);
            return std::unexpected(core::make_error(
                core::ErrorCode::STORAGE_FAILURE,
                std::format("The file '{}' could not be written.", temporary_path)));
        }
    }
    std::error_code rename_error;
    std::filesystem::rename(temporary_path, std::string{path}, rename_error);
    if (rename_error) {
        std::error_code remove_error;
        std::filesystem::remove(temporary_path, remove_error);
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The completed output could not be moved to "
                                         "'{}': {}.",
                                         path, rename_error.message())));
    }
    return {};
}

// The reader mirrors the documented record structure member by member;
// splitting it would separate the validation of one record across
// functions that share mutable reader state.
core::Result<ExperimentOutput>
load_experiment_output( // NOLINT(readability-function-cognitive-complexity)
    std::string_view path) {
    // The size bound of an untrusted record is the default output limit;
    // the limit recorded inside the file itself is untrusted and cannot
    // bound the read of that file.
    const std::uint64_t max_bytes = default_resource_limits().max_output_file_bytes;
    const core::Result<std::string> text = read_file(path, max_bytes);
    if (!text.has_value()) {
        return std::unexpected(text.error());
    }
    const core::Result<detail::JsonValue> document = detail::parse_json(*text);
    if (!document.has_value()) {
        return std::unexpected(document.error());
    }
    if (document->kind != detail::JsonValue::Kind::OBJECT) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             "The output record is invalid: the document root is not an object."));
    }

    RecordReader reader{};
    const std::string schema_version = reader.text(*document, "schema_version");
    if (reader.ok() && schema_version != core::OUTPUT_SCHEMA_VERSION) {
        return std::unexpected(core::make_error(
            core::ErrorCode::UNSUPPORTED_SCHEMA,
            std::format("The output declares schema version '{}' but this software "
                        "supports only '{}'.",
                        schema_version, core::OUTPUT_SCHEMA_VERSION)));
    }

    ExperimentOutput record;
    record.schema_version = core::OUTPUT_SCHEMA_VERSION;

    const detail::JsonValue& experiment = reader.object(*document, "experiment");
    record.experiment_name = reader.text(experiment, "name");
    record.model = reader.text(experiment, "model");
    record.model_version = reader.text(experiment, "model_version");
    record.software_version = reader.text(experiment, "software_version");
    const detail::JsonValue& build = reader.object(experiment, "build");
    record.build.compiler = reader.text(build, "compiler");
    record.build.compiler_version = reader.text(build, "compiler_version");
    record.build.operating_system = reader.text(build, "operating_system");
    record.build.target_processor = reader.text(build, "target_processor");
    record.build.git_commit = reader.text(build, "git_commit");
    record.build.build_type = reader.text(build, "build_type");
    record.build.executing_processor = reader.text(build, "executing_processor");

    const detail::JsonValue& units_node = reader.object(experiment, "units");
    const std::string system = reader.text(units_node, "system");
    if (reader.ok() && !units::parse_system_kind(system, record.unit_convention.kind)) {
        return std::unexpected(core::make_error(
            core::ErrorCode::STORAGE_FAILURE,
            std::format("The output record is invalid: unknown unit system '{}'.", system)));
    }
    record.unit_convention.mass_scale = reader.number(units_node, "mass_scale");
    record.unit_convention.length_scale = reader.number(units_node, "length_scale");
    record.unit_convention.time_scale = reader.number(units_node, "time_scale");
    // The unit labels are recorded for inspection and are not retained;
    // their presence and shape are validated so an accepted file is a
    // complete record of the documented format.
    const detail::JsonValue& labels = reader.object(units_node, "labels");
    reader.require_member(labels, "mass", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "length", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "time", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "energy", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "momentum", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "angular_momentum", detail::JsonValue::Kind::STRING);
    reader.require_member(labels, "acceleration", detail::JsonValue::Kind::STRING);

    const detail::JsonValue& parameters = reader.object(experiment, "model_parameters");
    record.model_parameters.gravitational_constant =
        reader.number(parameters, "gravitational_constant");
    record.model_parameters.softening_length = reader.number(parameters, "softening_length");

    const detail::JsonValue& solver = reader.object(experiment, "solver");
    const std::string method = reader.text(solver, "method");
    if (reader.ok() && !numerical::parse_integrator_kind(method, record.solver_method)) {
        return std::unexpected(core::make_error(
            core::ErrorCode::STORAGE_FAILURE,
            std::format("The output record is invalid: unknown solver method '{}'.", method)));
    }
    record.time_step = reader.number(solver, "time_step");
    record.requested_duration = reader.number(solver, "duration_requested");
    record.planned_steps = reader.count(solver, "steps_planned");
    // The solver property members are recorded for inspection and are not
    // retained; their presence and shape are validated.
    const detail::JsonValue& properties = reader.object(solver, "properties");
    reader.require_member(properties, "order", detail::JsonValue::Kind::NUMBER);
    reader.require_member(properties, "fixed_step", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "symplectic", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "time_reversible", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "explicit_method", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "has_local_error_estimate", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "problem_class", detail::JsonValue::Kind::STRING);
    reader.require_member(properties, "limitations", detail::JsonValue::Kind::STRING);

    const detail::JsonValue& execution = reader.object(experiment, "execution");
    record.backend = reader.text(execution, "backend");
    record.threads = reader.count(execution, "threads");
    record.precision = reader.text(execution, "precision");

    const detail::JsonValue& provenance = reader.object(experiment, "provenance");
    record.input_checksum = reader.text(provenance, "input_checksum");
    record.checksum_algorithm = reader.text(provenance, "checksum_algorithm");
    record.start_timestamp = reader.text(provenance, "start_timestamp");
    record.end_timestamp = reader.text(provenance, "end_timestamp");
    record.reproducibility_target = reader.text(provenance, "reproducibility_target");
    record.reduction_policy = reader.text(provenance, "reduction_policy");
    record.floating_point_flags = reader.text(provenance, "floating_point_flags");
    const std::string completion = reader.text(provenance, "completion_status");
    if (reader.ok() && !parse_completion_id(completion, record.completion.kind)) {
        return std::unexpected(core::make_error(
            core::ErrorCode::STORAGE_FAILURE,
            std::format("The output record is invalid: unknown completion status '{}'.",
                        completion)));
    }
    record.completion.detail = reader.text(provenance, "completion_detail");

    const detail::JsonValue& limits_node = reader.object(experiment, "resource_limits");
    record.limits.max_bodies = reader.count(limits_node, "max_bodies");
    record.limits.max_steps = reader.count(limits_node, "max_steps");
    record.limits.max_output_samples = reader.count(limits_node, "max_output_samples");
    record.limits.max_output_file_bytes = reader.count(limits_node, "max_output_file_bytes");
    record.limits.max_wall_clock_seconds = reader.number(limits_node, "max_wall_clock_seconds");

    // The diagnostics definitions are recorded for inspection and are not
    // retained; each definition must be an object that carries its four
    // documented members.
    const detail::JsonValue& definitions = reader.array(experiment, "diagnostics_definitions");
    for (const detail::JsonValue& definition : definitions.array) {
        reader.require_member(definition, "name", detail::JsonValue::Kind::STRING);
        reader.require_member(definition, "formula", detail::JsonValue::Kind::STRING);
        reader.require_member(definition, "assumptions", detail::JsonValue::Kind::STRING);
        reader.require_member(definition, "units", detail::JsonValue::Kind::STRING);
    }

    const detail::JsonValue& initial_node = reader.object(*document, "initial_state");
    std::size_t body_count = 0;
    if (reader.ok()) {
        const detail::JsonValue& masses = reader.array(initial_node, "masses");
        const detail::JsonValue& positions = reader.array(initial_node, "positions");
        const detail::JsonValue& velocities = reader.array(initial_node, "velocities");
        if (reader.ok()) {
            if (masses.array.size() != positions.array.size() ||
                masses.array.size() != velocities.array.size() || masses.array.empty()) {
                return std::unexpected(
                    core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                     "The output record is invalid: the initial state "
                                     "arrays must be nonempty and of equal length."));
            }
            record.initial_state.masses.reserve(masses.array.size());
            record.initial_state.positions.reserve(masses.array.size());
            record.initial_state.velocities.reserve(masses.array.size());
            for (const detail::JsonValue& mass : masses.array) {
                if (mass.kind != detail::JsonValue::Kind::NUMBER ||
                    !std::isfinite(mass.number_value)) {
                    return std::unexpected(core::make_error(
                        core::ErrorCode::STORAGE_FAILURE,
                        "The output record is invalid: a mass is not a finite number."));
                }
                record.initial_state.masses.push_back(mass.number_value);
            }
            for (const detail::JsonValue& position : positions.array) {
                record.initial_state.positions.push_back(reader.vector3(position));
            }
            for (const detail::JsonValue& velocity : velocities.array) {
                record.initial_state.velocities.push_back(reader.vector3(velocity));
            }
            body_count = record.initial_state.positions.size();
        }
    }

    if (const detail::JsonValue* final_node = document->find("final_state");
        final_node != nullptr) {
        const detail::JsonValue& masses = reader.array(*final_node, "masses");
        const detail::JsonValue& positions = reader.array(*final_node, "positions");
        const detail::JsonValue& velocities = reader.array(*final_node, "velocities");
        if (reader.ok()) {
            BodyRecords final_records;
            if (masses.array.size() != positions.array.size() ||
                masses.array.size() != velocities.array.size() ||
                masses.array.size() != body_count || masses.array.empty()) {
                return std::unexpected(
                    core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                     "The output record is invalid: the final state arrays "
                                     "must be nonempty, of equal length, and match the "
                                     "initial body count."));
            }
            final_records.masses.reserve(masses.array.size());
            final_records.positions.reserve(masses.array.size());
            final_records.velocities.reserve(masses.array.size());
            for (const detail::JsonValue& mass : masses.array) {
                if (mass.kind != detail::JsonValue::Kind::NUMBER ||
                    !std::isfinite(mass.number_value)) {
                    return std::unexpected(core::make_error(
                        core::ErrorCode::STORAGE_FAILURE,
                        "The output record is invalid: a mass is not a finite number."));
                }
                final_records.masses.push_back(mass.number_value);
            }
            for (const detail::JsonValue& position : positions.array) {
                final_records.positions.push_back(reader.vector3(position));
            }
            for (const detail::JsonValue& velocity : velocities.array) {
                final_records.velocities.push_back(reader.vector3(velocity));
            }
            record.final_state = std::move(final_records);
        }
    } else if (reader.ok() && record.completion.kind != CompletionKind::NUMERICAL_FAILURE) {
        return std::unexpected(core::make_error(
            core::ErrorCode::STORAGE_FAILURE,
            "The output record is invalid: the final state is absent although the run "
            "did not fail numerically."));
    }

    const detail::JsonValue& trajectory_node = reader.object(*document, "trajectory");
    record.trajectory_interval = reader.count(trajectory_node, "interval");
    // The masses are recorded once for the whole trajectory and are not
    // retained; they must be finite numbers, one per body.
    const detail::JsonValue& trajectory_masses = reader.array(trajectory_node, "masses");
    if (reader.ok() && trajectory_masses.array.size() != body_count) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             "The output record is invalid: the trajectory must carry one "
                             "mass per body."));
    }
    const bool masses_are_finite = std::all_of(
        trajectory_masses.array.begin(), trajectory_masses.array.end(),
        [](const detail::JsonValue& mass) {
            return mass.kind == detail::JsonValue::Kind::NUMBER && std::isfinite(mass.number_value);
        });
    if (!masses_are_finite) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             "The output record is invalid: a trajectory mass is not a finite "
                             "number."));
    }
    const detail::JsonValue& samples = reader.array(trajectory_node, "samples");
    if (reader.ok()) {
        record.trajectory.reserve(samples.array.size());
        for (const detail::JsonValue& sample : samples.array) {
            TrajectorySample parsed{};
            parsed.step = reader.count(sample, "step");
            parsed.time = reader.number(sample, "time");
            const detail::JsonValue& sample_positions = reader.array(sample, "positions");
            const detail::JsonValue& sample_velocities = reader.array(sample, "velocities");
            if (reader.ok()) {
                if (sample_positions.array.size() != sample_velocities.array.size() ||
                    sample_positions.array.size() != body_count) {
                    return std::unexpected(
                        core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                         "The output record is invalid: a trajectory sample "
                                         "must hold exactly the initial body count of "
                                         "positions and velocities."));
                }
                parsed.positions.reserve(sample_positions.array.size());
                parsed.velocities.reserve(sample_velocities.array.size());
                for (const detail::JsonValue& position : sample_positions.array) {
                    parsed.positions.push_back(reader.vector3(position));
                }
                for (const detail::JsonValue& velocity : sample_velocities.array) {
                    parsed.velocities.push_back(reader.vector3(velocity));
                }
                record.trajectory.push_back(std::move(parsed));
            }
        }
    }

    const detail::JsonValue& diagnostics_node = reader.object(*document, "diagnostics");
    record.diagnostics_interval = reader.count(diagnostics_node, "interval");
    const detail::JsonValue& diagnostics_samples = reader.array(diagnostics_node, "samples");
    if (reader.ok()) {
        record.diagnostics.reserve(diagnostics_samples.array.size());
        for (const detail::JsonValue& sample : diagnostics_samples.array) {
            DiagnosticsSample parsed{};
            parsed.step = reader.count(sample, "step");
            parsed.time = reader.number(sample, "time");
            parsed.snapshot.total_mass = reader.number(sample, "total_mass");
            parsed.snapshot.total_linear_momentum =
                reader.vector3(reader.array(sample, "total_linear_momentum"));
            parsed.snapshot.total_angular_momentum =
                reader.vector3(reader.array(sample, "total_angular_momentum"));
            parsed.snapshot.kinetic_energy = reader.number(sample, "kinetic_energy");
            parsed.snapshot.potential_energy = reader.number(sample, "potential_energy");
            parsed.snapshot.total_energy = reader.number(sample, "total_energy");
            if (const detail::JsonValue* minimum =
                    reader.ok() ? sample.find("min_pairwise_separation") : nullptr;
                minimum != nullptr) {
                if (minimum->kind != detail::JsonValue::Kind::NUMBER ||
                    !std::isfinite(minimum->number_value)) {
                    return std::unexpected(core::make_error(
                        core::ErrorCode::STORAGE_FAILURE,
                        "The output record is invalid: the minimum pairwise separation "
                        "is not a finite number."));
                }
                parsed.snapshot.min_pairwise_separation = minimum->number_value;
            }
            parsed.snapshot.max_acceleration_magnitude =
                reader.number(sample, "max_acceleration_magnitude");
            if (!reader.ok()) {
                break;
            }
            record.diagnostics.push_back(parsed);
        }
    }

    const detail::JsonValue& statistics = reader.object(*document, "run_statistics");
    record.statistics.steps_executed = reader.count(statistics, "steps_executed");
    record.statistics.end_time = reader.number(statistics, "end_time");
    record.statistics.wall_clock_seconds = reader.number(statistics, "wall_clock_seconds");
    record.statistics.force_evaluations = reader.count(statistics, "force_evaluations");
    record.statistics.pair_interactions = reader.count(statistics, "pair_interactions");

    if (!reader.ok()) {
        return std::unexpected(reader.take_error());
    }
    return record;
}

std::string export_trajectory_csv(const ExperimentOutput& record) {
    // Upper bound on one CSV row of one recorded body, in bytes: ten fields
    // of at most 24 characters plus separators.
    constexpr std::size_t CSV_BYTES_PER_ROW_BODY = 256;
    // Upper bound on the CSV header row in bytes.
    constexpr std::size_t CSV_HEADER_BYTES = 128;
    // The multiplication cannot overflow: a loaded record is bounded by the
    // output file size limit, and every recorded body of every sample needs
    // at least twenty bytes of text, so the product stays far below the
    // addressable range of size_t.
    std::string text;
    text.reserve((record.trajectory.size() * record.initial_state.positions.size() *
                  CSV_BYTES_PER_ROW_BODY) +
                 CSV_HEADER_BYTES);
    text += "step,time,body_index,mass,position_x,position_y,position_z,velocity_x,"
            "velocity_y,velocity_z\n";
    for (const TrajectorySample& sample : record.trajectory) {
        for (std::size_t body = 0; body < sample.positions.size(); ++body) {
            // The export precondition guarantees that masses and velocities
            // hold exactly as many entries as positions; the loader rejects
            // any other record and the runner preserves the equality.
            const double mass =
                record.initial_state.masses
                    [body]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            const math::Vec3 position =
                sample.positions
                    [body]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            const math::Vec3 velocity =
                sample.velocities
                    [body]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            text += std::format(
                "{},{:.17g},{},{:.17g},{:.17g},{:.17g},{:.17g},{:.17g},{:.17g},{:.17g}\n",
                sample.step, sample.time, body, mass, position.x, position.y, position.z,
                velocity.x, velocity.y, velocity.z);
        }
    }
    return text;
}

} // namespace genesis::data
