// GENESIS data: internal JSON text builder used by the output writer.
//
// The builder produces compact JSON text. Numbers are written in the
// shortest representation that round trips exactly: doubles through
// std::to_chars, integers in decimal notation. Strings are escaped per the
// JSON grammar and raw bytes are assumed to be valid UTF-8. This header is
// internal to the data layer.

#ifndef GENESIS_DATA_DETAIL_JSON_WRITER_HPP
#define GENESIS_DATA_DETAIL_JSON_WRITER_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace genesis::data::detail {

class JsonWriter {
public:
    JsonWriter() = default;

    void begin_object();
    void end_object();
    void begin_array();
    void end_array();
    /// Writes one object key. Must be followed by exactly one value call.
    void key(std::string_view name);
    void string_value(std::string_view value);
    /// Writes a finite double. The value must be finite; the builder does
    /// not encode infinity or NaN.
    void number_value(double value);
    void unsigned_value(std::uint64_t value);

    /// Returns the completed document text. The builder must be in the
    /// finished state, reached after closing the outermost container.
    [[nodiscard]] std::string take();

private:
    enum class Context : std::uint8_t {
        OBJECT,
        ARRAY,
    };

    void write_comma();
    void write_escaped(std::string_view value);

    std::string buffer_;
    std::vector<Context> stack_;
    // Byte storage per nesting level: IC23 section 3.2 bans
    // std::vector<bool>.
    std::vector<std::uint8_t> first_;
};

} // namespace genesis::data::detail

#endif // GENESIS_DATA_DETAIL_JSON_WRITER_HPP
