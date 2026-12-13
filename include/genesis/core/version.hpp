// GENESIS core: software version and build identity.
//
// The build identity is injected by CMake into the library implementation
// and recorded in experiment provenance as required by GENESIS section 14.2.

#ifndef GENESIS_CORE_VERSION_HPP
#define GENESIS_CORE_VERSION_HPP

#include <string>
#include <string_view>

namespace genesis::core {

/// Software version of the GENESIS distribution, in semantic versioning
/// format.
inline constexpr std::string_view GENESIS_VERSION = "0.1.0";

/// Experiment output schema version written by this software. Readers must
/// reject any other value as required by GENESIS section 13.4.
inline constexpr std::string_view OUTPUT_SCHEMA_VERSION = "0.1";

/// Experiment configuration schema version accepted by this software.
inline constexpr std::string_view CONFIG_SCHEMA_VERSION = "0.1";

/// Gravity model identifier recorded in experiment records.
inline constexpr std::string_view GRAVITY_MODEL_ID = "gravity.newtonian_nbody";

/// Gravity model documentation version (docs/science/gravity-model.md).
inline constexpr std::string_view GRAVITY_MODEL_VERSION = "0.1";

/// Build identity captured when the library was compiled.
struct BuildInfo {
    std::string_view compiler;
    std::string_view compiler_version;
    std::string_view operating_system;
    std::string_view target_processor;
    std::string_view git_commit;
    std::string_view build_type;
};

/// Returns the build identity of the linked library. The returned views
/// point to static storage with program lifetime. This function performs no
/// allocation and never fails.
[[nodiscard]] BuildInfo current_build_info() noexcept;

/// Model of the processor that executes the program, as the operating
/// system reports it, for the provenance field of GENESIS section 14.2.
/// Returns the empty string where the system exposes no processor model;
/// the empty value keeps the gap explicit in the record. The function
/// reads no other machine identifying data.
[[nodiscard]] std::string cpu_model();

} // namespace genesis::core

#endif // GENESIS_CORE_VERSION_HPP
