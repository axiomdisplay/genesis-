// GENESIS data: JSON text builder implementation.

#include "json_writer.hpp"

#include <array>
#include <charconv>

namespace genesis::data::detail {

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
    // Shortest representation that round trips exactly; the buffer of 32
    // characters is far above the longest double text of 24 characters,
    // so the conversion cannot fail. The check documents that contract.
    std::array<char, 32> text{};
    const auto result = std::to_chars(text.data(), text.data() + text.size(), value);
    if (result.ec == std::errc{}) {
        buffer_.append(text.data(), static_cast<std::size_t>(result.ptr - text.data()));
    } else {
        buffer_.push_back('0');
    }
    if (!first_.empty()) {
        first_.back() = 0;
    }
}

void JsonWriter::unsigned_value(std::uint64_t value) {
    write_comma();
    // Twenty decimal digits always fit the buffer of 24 characters, so
    // the conversion cannot fail.
    std::array<char, 24> text{};
    const auto result = std::to_chars(text.data(), text.data() + text.size(), value);
    if (result.ec == std::errc{}) {
        buffer_.append(text.data(), static_cast<std::size_t>(result.ptr - text.data()));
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
            if (static_cast<unsigned char>(character) < 0x20) {
                static constexpr const char* HEX_DIGITS = "0123456789abcdef";
                const auto code = static_cast<unsigned char>(character);
                buffer_ += "\\u00";
                buffer_.push_back(HEX_DIGITS[(code >> 4) & 0x0F]);
                buffer_.push_back(HEX_DIGITS[code & 0x0F]);
            } else {
                buffer_.push_back(character);
            }
            break;
        }
    }
    buffer_.push_back('"');
}

} // namespace genesis::data::detail
