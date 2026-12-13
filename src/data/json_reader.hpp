// GENESIS data: internal strict JSON reader used by the output loader.
//
// The reader accepts the JSON subset written by the output writer:
// objects, arrays, strings, and numbers. Booleans and null are rejected,
// as are raw control characters in strings and duplicate object member
// names, both required to be absent by RFC 8259. Parsing is depth limited
// and allocation is proportional to the input size, which the loader
// bounds before reading. This header is internal to the data layer.

#ifndef GENESIS_DATA_DETAIL_JSON_READER_HPP
#define GENESIS_DATA_DETAIL_JSON_READER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "genesis/core/error.hpp"

namespace genesis::data::detail {

/// A parsed JSON value. Object members are stored as parallel vectors of
/// keys and values; a vector of the type being defined is the sanctioned
/// pattern for self referential document models.
struct JsonValue {
    enum class Kind : std::uint8_t {
        OBJECT,
        ARRAY,
        STRING,
        NUMBER,
    };

    Kind kind{Kind::OBJECT};
    std::string string_value;
    double number_value{0.0};
    std::vector<JsonValue> array;
    std::vector<JsonValue> object;
    std::vector<std::string> keys;

    /// Returns the value of a key, or nullptr when absent.
    [[nodiscard]] const JsonValue* find(std::string_view name) const noexcept;
};

/// Maximum accepted container nesting depth. The output schema nests at
/// most six levels; the limit of 16 leaves a safety margin of ten.
inline constexpr std::size_t MAX_JSON_DEPTH = 16;

/// Maximum number of parsed values in one document. Each parsed value
/// occupies roughly one hundred bytes of memory, so this cap bounds the
/// parse memory to roughly 1.6 GiB even for a file at the size limit,
/// whose densest possible text could otherwise request several times
/// more. Records written within the default run limits stay far below
/// the cap.
inline constexpr std::size_t MAX_PARSED_VALUES = 16777216;

/// Parses one JSON document. The text must be valid UTF-8. Returns
/// STORAGE_FAILURE with a position description on malformed input.
[[nodiscard]] core::Result<JsonValue> parse_json(std::string_view text);

} // namespace genesis::data::detail

#endif // GENESIS_DATA_DETAIL_JSON_READER_HPP
