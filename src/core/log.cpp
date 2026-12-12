// GENESIS core: structured logging implementation.

#include "genesis/core/log.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <format>
#include <string>
#include <string_view>

namespace genesis::core::log {

namespace {

[[nodiscard]] std::atomic<Level>& level_state() noexcept {
    // Function local static storage avoids a global variable and static
    // initialization order concerns.
    static std::atomic<Level> value{Level::INFO};
    return value;
}

[[nodiscard]] std::string_view level_name(Level level) noexcept {
    switch (level) {
    case Level::ERROR:
        return "ERROR";
    case Level::WARN:
        return "WARN";
    case Level::INFO:
        return "INFO";
    case Level::DEBUG:
        return "DEBUG";
    case Level::TRACE:
        return "TRACE";
    }
    return "INFO";
}

[[nodiscard]] std::string timestamp() {
    const auto now = std::chrono::system_clock::now();
    // The format prints whole seconds, so the value is truncated to seconds.
    const auto truncated = std::chrono::floor<std::chrono::seconds>(now);
    // The chrono formatter writes UTC wall time for system clock values.
    return std::format("{:%Y-%m-%dT%H:%M:%S}Z", truncated);
}

} // namespace

bool parse_level(std::string_view text, Level& level) noexcept {
    if (text == "error") {
        level = Level::ERROR;
    } else if (text == "warn") {
        level = Level::WARN;
    } else if (text == "info") {
        level = Level::INFO;
    } else if (text == "debug") {
        level = Level::DEBUG;
    } else if (text == "trace") {
        level = Level::TRACE;
    } else {
        return false;
    }
    return true;
}

void set_level(Level level) noexcept {
    level_state().store(level);
}

Level current_level() noexcept {
    return level_state().load();
}

void write(Level level, std::string_view component, std::string_view message) {
    if (static_cast<std::uint8_t>(level) > static_cast<std::uint8_t>(level_state().load())) {
        return;
    }
    const std::string line =
        std::format("{} {} {}: {}", timestamp(), level_name(level), component, message);
    std::fputs(line.c_str(), stderr);
    std::fputc('\n', stderr);
}

} // namespace genesis::core::log
