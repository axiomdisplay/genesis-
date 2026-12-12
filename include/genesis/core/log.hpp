// GENESIS core: structured logging.
//
// Log levels follow GENESIS section 18.3. Records are written to standard
// error. Numerical diagnostics belong in the experiment output file, not in
// this stream; the logger is for experiment lifecycle events.
//
// Ownership and lifetime: the logger holds global state that is written by
// genesis::core::log::set_level and read by every log call. The state is a
// single atomic level value. This component is not thread safe for
// concurrent writes; the GENESIS 0.1.0 execution layer is single threaded.

#ifndef GENESIS_CORE_LOG_HPP
#define GENESIS_CORE_LOG_HPP

#include <cstdint>
#include <string_view>

namespace genesis::core::log {

/// Log levels ordered from most severe to most verbose. TRACE is disabled
/// unless explicitly selected.
enum class Level : std::uint8_t {
    ERROR = 0,
    WARN = 1,
    INFO = 2,
    DEBUG = 3,
    TRACE = 4,
};

/// Parses a level name. Valid names are the exact lowercase words error,
/// warn, info, debug, and trace. Returns false when the name is not one of
/// them.
[[nodiscard]] bool parse_level(std::string_view text, Level& level) noexcept;

/// Sets the global verbosity. Records at a more verbose level are dropped.
void set_level(Level level) noexcept;

/// Current global verbosity.
[[nodiscard]] Level current_level() noexcept;

/// Writes one record if the level is enabled. The component is a short
/// stable identifier such as "experiment" or "storage". This function
/// allocates for formatting.
void write(Level level, std::string_view component, std::string_view message);

inline void error(std::string_view component, std::string_view message) {
    write(Level::ERROR, component, message);
}
inline void warn(std::string_view component, std::string_view message) {
    write(Level::WARN, component, message);
}
inline void info(std::string_view component, std::string_view message) {
    write(Level::INFO, component, message);
}
inline void debug(std::string_view component, std::string_view message) {
    write(Level::DEBUG, component, message);
}
inline void trace(std::string_view component, std::string_view message) {
    write(Level::TRACE, component, message);
}

} // namespace genesis::core::log

#endif // GENESIS_CORE_LOG_HPP
