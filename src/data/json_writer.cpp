// GENESIS data: JSON text builder implementation.

#include "json_writer.hpp"

#include <array>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <system_error>
#include <utility>

namespace genesis::data::detail {

namespace {

// Buffer for one double in the shortest round trip representation. The
// longest double text needs 24 characters, sign and exponent included.
constexpr std::size_t DOUBLE_TEXT_CAPACITY = 32;
// Buffer for one 64 bit integer in decimal notation. Twenty digits cover
// the largest value.
constexpr std::size_t UNSIGNED_TEXT_CAPACITY = 24;
// The number of bits of one hexadecimal digit.
constexpr unsigned HEX_DIGIT_BITS = 4;
// The low bit mask of one hexadecimal digit. The mask is unsigned so the
// escape writer stays in unsigned arithmetic.
constexpr unsigned HEX_DIGIT_MASK = 0x0F;
// The smallest code point that must be written as an escaped control
// sequence: the printable text starts above it.
constexpr unsigned char ESCAPE_CONTROL_MAX = 0x20;

} // namespace

void JsonWriter::begin_object() {
    write_comma();
    buffer_.push_back('{');
    stack_.push_back(Context::OBJECT);
    first_.push_back(1);
}

void JsonWriter::end_object() {
    buffer_.push_back('}');
    stack_.pop_back();
    first_.pop_back();
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

void JsonWriter::begin_array() {
    write_comma();
    buffer_.push_back('[');
    stack_.push_back(Context::ARRAY);
    first_.push_back(1);
}

void JsonWriter::end_array() {
    buffer_.push_back(']');
    stack_.pop_back();
    first_.pop_back();
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

void JsonWriter::key(std::string_view name) {
    if (!first_.empty() && first_.back() == 0) {
        buffer_.push_back(',');
    }
    write_escaped(name);
    buffer_.push_back(':');
    // A key is always followed by its value; the value writer must not
    // emit another separator, so the object context keeps its first flag
    // until the value is written.
    first_.back() = 1;
}

void JsonWriter::string_value(std::string_view value) {
    write_comma();
    write_escaped(value);
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

void JsonWriter::number_value(double value) {
    write_comma();
    // Shortest representation that round trips exactly; the buffer
    // covers the longest double text with a wide margin, so the conversion
    // cannot fail. The assert enforces that contract in validation builds;
    // the fallback keeps the text well formed in a release build whose
    // contract was violated, which cannot happen for finite values.
    std::array<char, DOUBLE_TEXT_CAPACITY> text{};
    const auto result = std::to_chars(text.begin(), text.end(), value);
    assert(result.ec == std::errc{});
    if (result.ec == std::errc{}) {
        buffer_.append(text.begin(), result.ptr);
    } else {
        buffer_.push_back('0');
    }
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

void JsonWriter::unsigned_value(std::uint64_t value) {
    write_comma();
    // Twenty decimal digits cover every 64 bit value with a wide margin,
    // so the conversion cannot fail; the assert enforces the contract in
    // validation builds.
    std::array<char, UNSIGNED_TEXT_CAPACITY> text{};
    const auto result = std::to_chars(text.begin(), text.end(), value);
    assert(result.ec == std::errc{});
    if (result.ec == std::errc{}) {
        buffer_.append(text.begin(), result.ptr);
    } else {
        buffer_.push_back('0');
    }
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

std::string JsonWriter::take() {
    return std::move(buffer_);
}

void JsonWriter::write_comma() {
    if (first_.empty() || first_.back() != 0) {
        return;
    }
    buffer_.push_back(',');
}

void JsonWriter::write_escaped(std::string_view value) {
    buffer_.push_back('"');
    for (const char character : value) {
        switch (character) {
        case '"':
            buffer_ += "\\\"";
            break;
        case '\\':
            buffer_ += "\\\\";
            break;
        case '\n':
            buffer_ += "\\n";
            break;
        case '\r':
            buffer_ += "\\r";
            break;
        case '\t':
            buffer_ += "\\t";
            break;
        case '\b':
            buffer_ += "\\b";
            break;
        case '\f':
            buffer_ += "\\f";
            break;
        default:
            if (static_cast<unsigned char>(character) < ESCAPE_CONTROL_MAX) {
                // The hexadecimal digits of the JSON escape syntax; both
                // indices are masked to a hexadecimal digit, so the size
                // is fixed by the grammar.
                static constexpr std::string_view HEX_DIGITS{"0123456789abcdef"};
                const auto code = static_cast<unsigned>(static_cast<unsigned char>(character));
                buffer_ += "\\u00";
                // Both indices are masked to a hexadecimal digit, so the
                // fixed size of the digit table bounds them.
                // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                buffer_.push_back(HEX_DIGITS[(code >> HEX_DIGIT_BITS) & HEX_DIGIT_MASK]);
                buffer_.push_back(HEX_DIGITS[code & HEX_DIGIT_MASK]);
                // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            } else {
                buffer_.push_back(character);
            }
            break;
        }
    }
    buffer_.push_back('"');
}

} // namespace genesis::data::detail
