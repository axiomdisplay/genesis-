// GENESIS data: strict JSON reader implementation.

#include "json_reader.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

#include "text_utilities.hpp"

namespace genesis::data::detail {

const JsonValue* JsonValue::find(std::string_view name) const noexcept {
    const auto key_entry = std::find_if(keys.begin(), keys.end(),
                                        [name](const std::string& key) { return key == name; });
    if (key_entry == keys.end()) {
        return nullptr;
    }
    const auto index = static_cast<std::size_t>(key_entry - keys.begin());
    return &object[index];
}

namespace {

struct Cursor {
    std::string_view text;
    std::size_t position{0};

    [[nodiscard]] bool at_end() const noexcept { return position >= text.size(); }
    [[nodiscard]] char peek() const noexcept { return text[position]; }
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
            unsigned code_point = 0;
            for (int digit_index = 0; digit_index < 4; ++digit_index) {
                if (cursor.at_end()) {
                    return std::unexpected(cursor.failure("A unicode escape is incomplete."));
                }
                const char digit = cursor.peek();
                unsigned digit_value = 0;
                if (digit >= '0' && digit <= '9') {
                    digit_value = static_cast<unsigned>(digit - '0');
                } else if (digit >= 'a' && digit <= 'f') {
                    digit_value = static_cast<unsigned>(digit - 'a' + 10);
                } else if (digit >= 'A' && digit <= 'F') {
                    digit_value = static_cast<unsigned>(digit - 'A' + 10);
                } else {
                    return std::unexpected(
                        cursor.failure("A unicode escape contains a non hexadecimal digit."));
                }
                code_point = code_point * 16 + digit_value;
                cursor.advance();
            }
            if (code_point >= 0xD800 && code_point <= 0xDBFF) {
                // High surrogate: a low surrogate must follow.
                if (cursor.position + 1 >= cursor.text.size() ||
                    cursor.text[cursor.position] != '\\' ||
                    cursor.text[cursor.position + 1] != 'u') {
                    return std::unexpected(
                        cursor.failure("A high surrogate is not followed by a low "
                                       "surrogate."));
                }
                cursor.position += 2;
                unsigned low = 0;
                for (int digit_index = 0; digit_index < 4; ++digit_index) {
                    if (cursor.at_end()) {
                        return std::unexpected(cursor.failure("A unicode escape is incomplete."));
                    }
                    const char digit = cursor.peek();
                    unsigned digit_value = 0;
                    if (digit >= '0' && digit <= '9') {
                        digit_value = static_cast<unsigned>(digit - '0');
                    } else if (digit >= 'a' && digit <= 'f') {
                        digit_value = static_cast<unsigned>(digit - 'a' + 10);
                    } else if (digit >= 'A' && digit <= 'F') {
                        digit_value = static_cast<unsigned>(digit - 'A' + 10);
                    } else {
                        return std::unexpected(
                            cursor.failure("A unicode escape contains a non hexadecimal digit."));
                    }
                    low = low * 16 + digit_value;
                    cursor.advance();
                }
                if (low < 0xDC00 || low > 0xDFFF) {
                    return std::unexpected(
                        cursor.failure("A high surrogate is not followed by a low "
                                       "surrogate."));
                }
                code_point = 0x10000 + ((code_point - 0xD800) << 10) + (low - 0xDC00);
            } else if (code_point >= 0xDC00 && code_point <= 0xDFFF) {
                return std::unexpected(cursor.failure("A lone low surrogate is not valid."));
            }
            // Encode the code point as UTF-8.
            if (code_point < 0x80) {
                value.push_back(static_cast<char>(code_point));
            } else if (code_point < 0x800) {
                value.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
                value.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
            } else if (code_point < 0x10000) {
                value.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
                value.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
                value.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
            } else {
                value.push_back(static_cast<char>(0xF0 | (code_point >> 18)));
                value.push_back(static_cast<char>(0x80 | ((code_point >> 12) & 0x3F)));
                value.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
                value.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
            }
            continue;
        }
        default:
            return std::unexpected(cursor.failure("An escape sequence is not valid."));
        }
        cursor.advance();
    }
}

[[nodiscard]] core::Result<double> parse_number(Cursor& cursor) {
    const std::size_t begin = cursor.position;
    if (!cursor.at_end() && cursor.peek() == '-') {
        cursor.advance();
    }
    std::size_t integer_digits = 0;
    while (!cursor.at_end() && cursor.peek() >= '0' && cursor.peek() <= '9') {
        ++integer_digits;
        cursor.advance();
    }
    if (integer_digits == 0) {
        return std::unexpected(cursor.failure("A number has no digits."));
    }
    const std::size_t number_begin = begin + (cursor.text[begin] == '-' ? 1 : 0);
    if (integer_digits > 1 && cursor.text[number_begin] == '0') {
        return std::unexpected(cursor.failure("A number has a leading zero."));
    }
    if (!cursor.at_end() && cursor.peek() == '.') {
        cursor.advance();
        std::size_t fraction_digits = 0;
        while (!cursor.at_end() && cursor.peek() >= '0' && cursor.peek() <= '9') {
            ++fraction_digits;
            cursor.advance();
        }
        if (fraction_digits == 0) {
            return std::unexpected(cursor.failure("A number fraction is incomplete."));
        }
    }
    if (!cursor.at_end() && (cursor.peek() == 'e' || cursor.peek() == 'E')) {
        cursor.advance();
        if (!cursor.at_end() && (cursor.peek() == '-' || cursor.peek() == '+')) {
            cursor.advance();
        }
        std::size_t exponent_digits = 0;
        while (!cursor.at_end() && cursor.peek() >= '0' && cursor.peek() <= '9') {
            ++exponent_digits;
            cursor.advance();
        }
        if (exponent_digits == 0) {
            return std::unexpected(cursor.failure("A number exponent is incomplete."));
        }
    }
    double value = 0.0;
    const auto result =
        std::from_chars(cursor.text.data() + begin, cursor.text.data() + cursor.position, value);
    if (result.ec != std::errc{} || result.ptr != cursor.text.data() + cursor.position ||
        !std::isfinite(value)) {
        return std::unexpected(cursor.failure("A number is not a finite value."));
    }
    return value;
}

[[nodiscard]] core::Result<JsonValue> parse_value(Cursor& cursor, std::size_t depth,
                                                  std::size_t& value_count) {
    if (depth > MAX_JSON_DEPTH) {
        return std::unexpected(cursor.failure("The nesting depth exceeds the accepted "
                                              "limit."));
    }
    if (++value_count > MAX_PARSED_VALUES) {
        return std::unexpected(cursor.failure("The document holds more values than the "
                                              "accepted limit."));
    }
    cursor.skip_whitespace();
    if (cursor.at_end()) {
        return std::unexpected(cursor.failure("A value is expected."));
    }
    const char character = cursor.peek();
    if (character == '{') {
        cursor.advance();
        JsonValue value{};
        value.kind = detail::JsonValue::Kind::OBJECT;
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
                return std::unexpected(cursor.failure("Expected ':' after an object "
                                                      "key."));
            }
            cursor.advance();
            core::Result<JsonValue> member = parse_value(cursor, depth + 1, value_count);
            if (!member.has_value()) {
                return std::unexpected(member.error());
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
    if (character == '[') {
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
