// GENESIS data: strict JSON reader implementation.

#include "json_reader.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>

#include "genesis/core/error.hpp"
#include "text_utilities.hpp"

namespace genesis::data::detail {

const JsonValue* JsonValue::find(std::string_view name) const noexcept {
    const auto key_entry = std::find_if(keys.begin(), keys.end(),
                                        [name](const std::string& key) { return key == name; });
    if (key_entry == keys.end()) {
        return nullptr;
    }
    // The keys and object vectors have equal length by construction, so
    // the index of the found key is a valid index into object.
    const auto index = static_cast<std::size_t>(key_entry - keys.begin());
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return &object[index];
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
}

namespace {

// The constants below are defined by the JSON grammar and the Unicode
// Standard: the four hexadecimal digits of a unicode escape, the value
// base of hexadecimal digits, the surrogate halves, the supplementary
// plane offset, and the UTF-8 encoding thresholds and payload bits.
constexpr int UNICODE_ESCAPE_DIGITS = 4;
// The two characters '\\' and 'u' that introduce a unicode escape.
constexpr std::size_t UNICODE_ESCAPE_PREFIX = 2;
constexpr unsigned HEXADECIMAL_LETTER_BASE = 10;
constexpr unsigned HEXADECIMAL_BASE = 16;
constexpr unsigned LONG_SURROGATE_MIN = 0xD800;
constexpr unsigned LONG_SURROGATE_MAX = 0xDFFF;
constexpr unsigned HIGH_SURROGATE_MAX = 0xDBFF;
constexpr unsigned LOW_SURROGATE_MIN = 0xDC00;
constexpr unsigned SUPPLEMENTARY_BASE = 0x10000;
constexpr unsigned SUPPLEMENTARY_SHIFT = 10;
constexpr unsigned TWO_BYTE_LIMIT = 0x80;
constexpr unsigned THREE_BYTE_LIMIT = 0x800;
constexpr unsigned UTF8_CONTINUATION_PREFIX = 0x80;
constexpr unsigned UTF8_TWO_BYTE_PREFIX = 0xC0;
constexpr unsigned UTF8_THREE_BYTE_PREFIX = 0xE0;
constexpr unsigned UTF8_FOUR_BYTE_PREFIX = 0xF0;
constexpr unsigned UTF8_PAYLOAD_BITS = 6;
constexpr unsigned UTF8_PAYLOAD_MASK = 0x3F;
/// First code point above the control characters of US ASCII; RFC 8259
/// requires every code point below it inside a string to be escaped.
constexpr unsigned CONTROL_LIMIT = 0x20;
constexpr unsigned UTF8_SHIFT_TWELVE = 12;
constexpr unsigned UTF8_SHIFT_EIGHTEEN = 18;

struct Cursor {
    std::string_view text;
    std::size_t position{0};

    [[nodiscard]] bool at_end() const noexcept { return position >= text.size(); }
    // The caller guarantees position < size: every call site checks at_end
    // first, and advance moves by single characters only after that check.
    [[nodiscard]] char peek() const noexcept {
        return text
            [position]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    }
    void advance() noexcept { ++position; }
    void skip_whitespace() noexcept {
        while (!at_end()) {
            const char character = peek();
            if (character == ' ' || character == '\t' || character == '\n' || character == '\r') {
                advance();
            } else {
                break;
            }
        }
    }
    [[nodiscard]] core::Error failure(std::string_view message) const {
        return core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                std::format("Malformed output at byte {}: {}", position, message));
    }
};

/// Decodes one hexadecimal digit into its value. Returns false for every
/// character that is not a hexadecimal digit.
[[nodiscard]] bool hex_digit_value(char digit, unsigned& value) noexcept {
    if (digit >= '0' && digit <= '9') {
        value = static_cast<unsigned>(digit - '0');
        return true;
    }
    if (digit >= 'a' && digit <= 'f') {
        value = static_cast<unsigned>(digit - 'a') + HEXADECIMAL_LETTER_BASE;
        return true;
    }
    if (digit >= 'A' && digit <= 'F') {
        value = static_cast<unsigned>(digit - 'A') + HEXADECIMAL_LETTER_BASE;
        return true;
    }
    return false;
}

/// Reads the four hexadecimal digits of one unicode escape into a code
/// point value without surrogate interpretation.
[[nodiscard]] core::Result<unsigned> parse_hex_escape(Cursor& cursor) {
    unsigned code_point = 0;
    for (int digit_index = 0; digit_index < UNICODE_ESCAPE_DIGITS; ++digit_index) {
        if (cursor.at_end()) {
            return std::unexpected(cursor.failure("A unicode escape is incomplete."));
        }
        unsigned digit_value = 0;
        if (!hex_digit_value(cursor.peek(), digit_value)) {
            return std::unexpected(
                cursor.failure("A unicode escape contains a non hexadecimal digit."));
        }
        code_point = (code_point * HEXADECIMAL_BASE) + digit_value;
        cursor.advance();
    }
    return code_point;
}

/// Appends the UTF-8 encoding of a code point to the value.
void encode_utf8(unsigned code_point, std::string& value) {
    if (code_point < TWO_BYTE_LIMIT) {
        value.push_back(static_cast<char>(code_point));
    } else if (code_point < THREE_BYTE_LIMIT) {
        value.push_back(
            static_cast<char>(UTF8_TWO_BYTE_PREFIX | (code_point >> UTF8_PAYLOAD_BITS)));
        value.push_back(
            static_cast<char>(UTF8_CONTINUATION_PREFIX | (code_point & UTF8_PAYLOAD_MASK)));
    } else if (code_point < SUPPLEMENTARY_BASE) {
        value.push_back(
            static_cast<char>(UTF8_THREE_BYTE_PREFIX | (code_point >> UTF8_SHIFT_TWELVE)));
        value.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX |
                                          ((code_point >> UTF8_PAYLOAD_BITS) & UTF8_PAYLOAD_MASK)));
        value.push_back(
            static_cast<char>(UTF8_CONTINUATION_PREFIX | (code_point & UTF8_PAYLOAD_MASK)));
    } else {
        value.push_back(
            static_cast<char>(UTF8_FOUR_BYTE_PREFIX | (code_point >> UTF8_SHIFT_EIGHTEEN)));
        value.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX |
                                          ((code_point >> UTF8_SHIFT_TWELVE) & UTF8_PAYLOAD_MASK)));
        value.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX |
                                          ((code_point >> UTF8_PAYLOAD_BITS) & UTF8_PAYLOAD_MASK)));
        value.push_back(
            static_cast<char>(UTF8_CONTINUATION_PREFIX | (code_point & UTF8_PAYLOAD_MASK)));
    }
}

/// Decodes one unicode escape, including a surrogate pair, into its code
/// point and appends its UTF-8 encoding to the value.
[[nodiscard]] core::VoidResult parse_unicode_escape(Cursor& cursor, std::string& value) {
    const core::Result<unsigned> high = parse_hex_escape(cursor);
    if (!high.has_value()) {
        return std::unexpected(high.error());
    }
    unsigned code_point = *high;
    if (code_point >= LONG_SURROGATE_MIN && code_point <= HIGH_SURROGATE_MAX) {
        // High surrogate: a low surrogate must follow. The size check in
        // the first condition guards both index reads.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (cursor.position + 1 >= cursor.text.size() || cursor.text[cursor.position] != '\\' ||
            cursor.text[cursor.position + 1] != 'u') {
            return std::unexpected(
                cursor.failure("A high surrogate is not followed by a low surrogate."));
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        cursor.position += UNICODE_ESCAPE_PREFIX;
        const core::Result<unsigned> low = parse_hex_escape(cursor);
        if (!low.has_value()) {
            return std::unexpected(low.error());
        }
        if (*low < LOW_SURROGATE_MIN || *low > LONG_SURROGATE_MAX) {
            return std::unexpected(
                cursor.failure("A high surrogate is not followed by a low surrogate."));
        }
        code_point = SUPPLEMENTARY_BASE +
                     ((code_point - LONG_SURROGATE_MIN) << SUPPLEMENTARY_SHIFT) +
                     (*low - LOW_SURROGATE_MIN);
    } else if (code_point >= LOW_SURROGATE_MIN && code_point <= LONG_SURROGATE_MAX) {
        return std::unexpected(cursor.failure("A lone low surrogate is not valid."));
    }
    encode_utf8(code_point, value);
    return {};
}

[[nodiscard]] core::Result<std::string> parse_string(Cursor& cursor) {
    if (cursor.at_end() || cursor.peek() != '"') {
        return std::unexpected(cursor.failure("Expected a quoted string."));
    }
    cursor.advance();
    std::string value;
    while (true) {
        if (cursor.at_end()) {
            return std::unexpected(cursor.failure("A string is not closed."));
        }
        const char character = cursor.peek();
        if (character == '"') {
            cursor.advance();
            return value;
        }
        if (character != '\\') {
            // RFC 8259 requires every control character inside a string
            // to be escaped; the raw form is rejected so the reader accepts
            // only the documents the format defines.
            if (static_cast<unsigned char>(character) < CONTROL_LIMIT) {
                return std::unexpected(
                    cursor.failure("A string contains a raw control character."));
            }
            value.push_back(character);
            cursor.advance();
            continue;
        }
        cursor.advance();
        if (cursor.at_end()) {
            return std::unexpected(cursor.failure("An escape sequence is incomplete."));
        }
        const char escaped = cursor.peek();
        switch (escaped) {
        case '"':
            value.push_back('"');
            break;
        case '\\':
            value.push_back('\\');
            break;
        case '/':
            value.push_back('/');
            break;
        case 'n':
            value.push_back('\n');
            break;
        case 'r':
            value.push_back('\r');
            break;
        case 't':
            value.push_back('\t');
            break;
        case 'b':
            value.push_back('\b');
            break;
        case 'f':
            value.push_back('\f');
            break;
        case 'u': {
            cursor.advance();
            if (const core::VoidResult escape = parse_unicode_escape(cursor, value);
                !escape.has_value()) {
                return std::unexpected(escape.error());
            }
            continue;
        }
        default:
            return std::unexpected(cursor.failure("An escape sequence is not valid."));
        }
        cursor.advance();
    }
}

/// Advances the cursor over one run of decimal digits and returns its
/// length.
[[nodiscard]] std::size_t scan_digits(Cursor& cursor) noexcept {
    std::size_t digits = 0;
    while (!cursor.at_end() && cursor.peek() >= '0' && cursor.peek() <= '9') {
        ++digits;
        cursor.advance();
    }
    return digits;
}

[[nodiscard]] core::Result<double> parse_number(Cursor& cursor) {
    const std::size_t begin = cursor.position;
    if (!cursor.at_end() && cursor.peek() == '-') {
        cursor.advance();
    }
    const std::size_t integer_digits = scan_digits(cursor);
    if (integer_digits == 0) {
        return std::unexpected(cursor.failure("A number has no digits."));
    }
    // The window holds at least the sign and one digit, so both reads lie
    // inside the parsed text.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    const std::size_t number_begin = begin + (cursor.text[begin] == '-' ? 1 : 0);
    if (integer_digits > 1 && cursor.text[number_begin] == '0') {
        return std::unexpected(cursor.failure("A number has a leading zero."));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (!cursor.at_end() && cursor.peek() == '.') {
        cursor.advance();
        if (scan_digits(cursor) == 0) {
            return std::unexpected(cursor.failure("A number fraction is incomplete."));
        }
    }
    if (!cursor.at_end() && (cursor.peek() == 'e' || cursor.peek() == 'E')) {
        cursor.advance();
        if (!cursor.at_end() && (cursor.peek() == '-' || cursor.peek() == '+')) {
            cursor.advance();
        }
        if (scan_digits(cursor) == 0) {
            return std::unexpected(cursor.failure("A number exponent is incomplete."));
        }
    }
    // The scanned window lies inside the parsed text; the substring view
    // carries the bounds and its iterators need no pointer arithmetic.
    const std::string_view number_text = cursor.text.substr(begin, cursor.position - begin);
    double value = 0.0;
    const auto result = std::from_chars(number_text.begin(), number_text.end(), value);
    if (result.ec != std::errc{} || result.ptr != number_text.end() || !std::isfinite(value)) {
        return std::unexpected(cursor.failure("A number is not a finite value."));
    }
    return value;
}

[[nodiscard]] core::Result<JsonValue> parse_value(Cursor& cursor, std::size_t depth,
                                                  std::size_t& value_count);

// The object parser participates in the depth bounded recursion of
// parse_value; see the recursion note there.
// NOLINTBEGIN(misc-no-recursion)
[[nodiscard]] core::Result<JsonValue> parse_object(Cursor& cursor, std::size_t depth,
                                                   std::size_t& value_count) {
    cursor.advance();
    JsonValue value{};
    value.kind = detail::JsonValue::Kind::OBJECT;
    // RFC 8259 requires object member names to be unique; a duplicate is
    // rejected instead of silently keeping the first value. The membership
    // test runs against a hash set: a linear scan over the accumulated
    // keys is quadratic in the member count, so one wide object inside a
    // file at the documented size bound could consume unbounded processor
    // time, which the untrusted input rules of IC23 11.3 forbid. The set
    // stores one key copy per member; its allocation stays proportional
    // to the input size, which the loader bounds before reading.
    std::unordered_set<std::string> seen_keys;
    cursor.skip_whitespace();
    if (!cursor.at_end() && cursor.peek() == '}') {
        cursor.advance();
        return value;
    }
    while (true) {
        cursor.skip_whitespace();
        core::Result<std::string> key = parse_string(cursor);
        if (!key.has_value()) {
            return std::unexpected(key.error());
        }
        cursor.skip_whitespace();
        if (cursor.at_end() || cursor.peek() != ':') {
            return std::unexpected(cursor.failure("Expected ':' after an object key."));
        }
        cursor.advance();
        core::Result<JsonValue> member = parse_value(cursor, depth + 1, value_count);
        if (!member.has_value()) {
            return std::unexpected(member.error());
        }
        if (!seen_keys.insert(*key).second) {
            return std::unexpected(
                cursor.failure(std::format("An object defines the key '{}' twice.", *key)));
        }
        value.keys.push_back(std::move(*key));
        value.object.push_back(std::move(*member));
        cursor.skip_whitespace();
        if (cursor.at_end()) {
            return std::unexpected(cursor.failure("An object is not closed."));
        }
        if (cursor.peek() == ',') {
            cursor.advance();
            continue;
        }
        if (cursor.peek() == '}') {
            cursor.advance();
            return value;
        }
        return std::unexpected(cursor.failure("Expected ',' or '}' in an object."));
    }
}
// NOLINTEND(misc-no-recursion)

// The array parser participates in the depth bounded recursion of
// parse_value; see the recursion note there.
// NOLINTBEGIN(misc-no-recursion)
[[nodiscard]] core::Result<JsonValue> parse_array(Cursor& cursor, std::size_t depth,
                                                  std::size_t& value_count) {
    cursor.advance();
    JsonValue value{};
    value.kind = JsonValue::Kind::ARRAY;
    cursor.skip_whitespace();
    if (!cursor.at_end() && cursor.peek() == ']') {
        cursor.advance();
        return value;
    }
    while (true) {
        core::Result<JsonValue> element = parse_value(cursor, depth + 1, value_count);
        if (!element.has_value()) {
            return std::unexpected(element.error());
        }
        value.array.push_back(std::move(*element));
        cursor.skip_whitespace();
        if (cursor.at_end()) {
            return std::unexpected(cursor.failure("An array is not closed."));
        }
        if (cursor.peek() == ',') {
            cursor.advance();
            continue;
        }
        if (cursor.peek() == ']') {
            cursor.advance();
            return value;
        }
        return std::unexpected(cursor.failure("Expected ',' or ']' in an array."));
    }
}
// NOLINTEND(misc-no-recursion)

// The parser is recursive by the shape of the JSON grammar; the recursion
// depth is bounded by MAX_JSON_DEPTH, which the depth check below
// enforces before every recursive call.
// NOLINTBEGIN(misc-no-recursion)
[[nodiscard]] core::Result<JsonValue> parse_value(Cursor& cursor, std::size_t depth,
                                                  std::size_t& value_count) {
    if (depth > MAX_JSON_DEPTH) {
        return std::unexpected(cursor.failure("The nesting depth exceeds the accepted limit."));
    }
    if (++value_count > MAX_PARSED_VALUES) {
        return std::unexpected(
            cursor.failure("The document holds more values than the accepted limit."));
    }
    cursor.skip_whitespace();
    if (cursor.at_end()) {
        return std::unexpected(cursor.failure("A value is expected."));
    }
    const char character = cursor.peek();
    if (character == '{') {
        return parse_object(cursor, depth, value_count);
    }
    if (character == '[') {
        return parse_array(cursor, depth, value_count);
    }
    if (character == '"') {
        core::Result<std::string> text = parse_string(cursor);
        if (!text.has_value()) {
            return std::unexpected(text.error());
        }
        JsonValue value{};
        value.kind = JsonValue::Kind::STRING;
        value.string_value = std::move(*text);
        return value;
    }
    if (character == 't' || character == 'f' || character == 'n') {
        return std::unexpected(cursor.failure("Booleans and null are not part of the "
                                              "output schema."));
    }
    const core::Result<double> number = parse_number(cursor);
    if (!number.has_value()) {
        return std::unexpected(number.error());
    }
    JsonValue value{};
    value.kind = JsonValue::Kind::NUMBER;
    value.number_value = *number;
    return value;
}
// NOLINTEND(misc-no-recursion)

} // namespace

core::Result<JsonValue> parse_json(std::string_view text) {
    if (!is_valid_utf8(text)) {
        return std::unexpected(core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                                "The output is not valid UTF-8 text."));
    }
    Cursor cursor{text};
    std::size_t value_count = 0;
    core::Result<JsonValue> value = parse_value(cursor, 0, value_count);
    if (!value.has_value()) {
        return value;
    }
    cursor.skip_whitespace();
    if (!cursor.at_end()) {
        return std::unexpected(cursor.failure("Content follows the document end."));
    }
    return value;
}

} // namespace genesis::data::detail
