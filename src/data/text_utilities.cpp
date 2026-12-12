// GENESIS data: UTF-8 validation implementation.
//
// The constants below are the byte values of the UTF-8 transformation
// format as defined by the Unicode Standard and ISO 10646: the lead byte
// ranges of two, three, and four byte sequences, the continuation byte
// mask and value, the six payload bits of a continuation byte, the code
// point limits of each sequence length, and the surrogate range.

#include "text_utilities.hpp"

#include <cstddef>
#include <string_view>

namespace genesis::data::detail {

namespace {

// Two byte lead bytes run from 0xC2; the overlong range starts below it.
constexpr unsigned char TWO_BYTE_LEAD_MIN = 0xC2;
// Two byte lead bytes end at 0xDF.
constexpr unsigned char TWO_BYTE_LEAD_MAX = 0xDF;
// Three byte lead bytes run from 0xE0.
constexpr unsigned char THREE_BYTE_LEAD_MIN = 0xE0;
// Three byte lead bytes end at 0xEF; the four byte range starts at 0xF0.
constexpr unsigned char THREE_BYTE_LEAD_MAX = 0xEF;
// Four byte lead bytes run from 0xF0.
constexpr unsigned char FOUR_BYTE_LEAD_MIN = 0xF0;
// Four byte lead bytes end at 0xF4; above that the code point exceeds the
// Unicode limit.
constexpr unsigned char FOUR_BYTE_LEAD_MAX = 0xF4;
// A continuation byte carries the bit pattern 10xxxxxx. The mask and value
// are unsigned so the byte classification stays in unsigned arithmetic.
constexpr unsigned CONTINUATION_MASK = 0xC0;
constexpr unsigned CONTINUATION_VALUE = 0x80;
// The payload bits of one continuation byte.
constexpr unsigned CONTINUATION_PAYLOAD_BITS = 0x3F;
// The lead byte payload mask before shifting out the prefix bits: one
// full byte of payload bits reduced by the prefix length.
constexpr unsigned LEAD_PAYLOAD_MASK_BASE = 0xFF;
// The lead byte carries (continuation_count + 2) payload bits, so the
// shift amount removes exactly those bits from the lead byte.
constexpr unsigned LEAD_PAYLOAD_SHIFT_BASE = 2;
// Each continuation byte contributes six payload bits.
constexpr unsigned PAYLOAD_BITS_PER_CONTINUATION = 6;
// Smallest code point that needs a two, three, or four byte sequence.
constexpr unsigned long TWO_BYTE_CODE_POINT_MIN = 0x80;
constexpr unsigned long THREE_BYTE_CODE_POINT_MIN = 0x800;
constexpr unsigned long FOUR_BYTE_CODE_POINT_MIN = 0x10000;
// Largest code point of the Unicode Standard.
constexpr unsigned long MAXIMUM_CODE_POINT = 0x10FFFF;
// The surrogate half range, excluded from UTF-8.
constexpr unsigned long SURROGATE_MIN = 0xD800;
constexpr unsigned long SURROGATE_MAX = 0xDFFF;

} // namespace

bool is_valid_utf8(std::string_view text) noexcept {
    std::size_t index = 0;
    const std::size_t size = text.size();
    while (index < size) {
        // The loop condition bounds the index before the read.
        const auto lead = static_cast<unsigned char>(
            text[index]); // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (lead < CONTINUATION_VALUE) {
            // A one byte sequence: an ASCII code point.
            ++index;
            continue;
        }
        std::size_t continuation_count = 0;
        unsigned long minimum_code_point = 0;
        if (lead >= TWO_BYTE_LEAD_MIN && lead <= TWO_BYTE_LEAD_MAX) {
            continuation_count = 1;
            minimum_code_point = TWO_BYTE_CODE_POINT_MIN;
        } else if (lead >= THREE_BYTE_LEAD_MIN && lead <= THREE_BYTE_LEAD_MAX) {
            continuation_count = 2;
            minimum_code_point = THREE_BYTE_CODE_POINT_MIN;
        } else if (lead >= FOUR_BYTE_LEAD_MIN && lead <= FOUR_BYTE_LEAD_MAX) {
            continuation_count = 3;
            minimum_code_point = FOUR_BYTE_CODE_POINT_MIN;
        } else {
            // Continuation byte as lead, overlong two byte lead, or lead
            // beyond the Unicode limit.
            return false;
        }
        if (index + continuation_count >= size) {
            return false;
        }
        // The size check above bounds index + offset for every offset of
        // both loops below.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (std::size_t offset = 1; offset <= continuation_count; ++offset) {
            const auto continuation =
                static_cast<unsigned>(static_cast<unsigned char>(text[index + offset]));
            if ((continuation & CONTINUATION_MASK) != CONTINUATION_VALUE) {
                return false;
            }
        }
        // Reconstruct the code point to reject surrogates and overlong
        // encodings. The lead payload mask removes the prefix bits of the
        // lead byte.
        unsigned long code_point =
            static_cast<unsigned>(lead) &
            (LEAD_PAYLOAD_MASK_BASE >> (continuation_count + LEAD_PAYLOAD_SHIFT_BASE));
        for (std::size_t offset = 1; offset <= continuation_count; ++offset) {
            const auto continuation =
                static_cast<unsigned>(static_cast<unsigned char>(text[index + offset]));
            code_point = (code_point << PAYLOAD_BITS_PER_CONTINUATION) |
                         (continuation & CONTINUATION_PAYLOAD_BITS);
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        if (code_point < minimum_code_point || code_point > MAXIMUM_CODE_POINT ||
            (code_point >= SURROGATE_MIN && code_point <= SURROGATE_MAX)) {
            return false;
        }
        index += continuation_count + 1;
    }
    return true;
}

} // namespace genesis::data::detail
