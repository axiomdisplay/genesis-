// GENESIS data: UTF-8 validation implementation.

#include "text_utilities.hpp"

namespace genesis::data::detail {

bool is_valid_utf8(std::string_view text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    std::size_t index = 0;
    const std::size_t size = text.size();
    while (index < size) {
        const unsigned char lead = bytes[index];
        if (lead < 0x80) {
            ++index;
            continue;
        }
        std::size_t continuation_count = 0;
        unsigned long minimum_code_point = 0;
        if (lead >= 0xC2 && lead <= 0xDF) {
            continuation_count = 1;
            minimum_code_point = 0x80;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            continuation_count = 2;
            minimum_code_point = 0x800;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            continuation_count = 3;
            minimum_code_point = 0x10000;
        } else {
            // Continuation byte as lead, overlong two byte lead, or lead
            // beyond U+10FFFF.
            return false;
        }
        if (index + continuation_count >= size) {
            return false;
        }
        for (std::size_t offset = 1; offset <= continuation_count; ++offset) {
            const unsigned char continuation = bytes[index + offset];
            if ((continuation & 0xC0) != 0x80) {
                return false;
            }
        }
        // Reconstruct the code point to reject surrogates and overlong
        // encodings.
        unsigned long code_point = lead & (0xFF >> (continuation_count + 2));
        for (std::size_t offset = 1; offset <= continuation_count; ++offset) {
            code_point = (code_point << 6) | (bytes[index + offset] & 0x3F);
        }
        if (code_point < minimum_code_point || code_point > 0x10FFFF ||
            (code_point >= 0xD800 && code_point <= 0xDFFF)) {
            return false;
        }
        index += continuation_count + 1;
    }
    return true;
}

} // namespace genesis::data::detail
