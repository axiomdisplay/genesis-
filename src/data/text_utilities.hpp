// GENESIS data: internal text utilities shared by the configuration and
// output parsers. This header is internal to the data layer and is not
// installed or exported.

#ifndef GENESIS_DATA_DETAIL_TEXT_UTILITIES_HPP
#define GENESIS_DATA_DETAIL_TEXT_UTILITIES_HPP

#include <string_view>

namespace genesis::data::detail {

/// True when the text is well formed UTF-8: no overlong encodings, no
/// surrogate code points, no invalid continuation bytes, and no code point
/// beyond U+10FFFF. External text input is validated with this predicate
/// before parsing, as required by IC23 section 11.2.
[[nodiscard]] bool is_valid_utf8(std::string_view text) noexcept;

} // namespace genesis::data::detail

#endif // GENESIS_DATA_DETAIL_TEXT_UTILITIES_HPP
