// GENESIS data: integrity checksum for experiment inputs.
//
// The checksum is FNV-1a with 64 bits. It is a non cryptographic integrity
// checksum: it detects accidental file corruption, and it is not a security
// mechanism. The algorithm and its published test vectors are described by
// the reference in docs/user-guide/output-format.md. Cryptographic needs
// must use established implementations, as required by IC23 section 11.4.

#ifndef GENESIS_DATA_CHECKSUM_HPP
#define GENESIS_DATA_CHECKSUM_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"

namespace genesis::data {

/// Algorithm identifier written next to every checksum value.
inline constexpr std::string_view CHECKSUM_ALGORITHM_ID = "fnv1a64";

/// Computes the FNV-1a 64 bit checksum of a byte range.
[[nodiscard]] std::uint64_t fnv1a64(std::span<const std::byte> bytes) noexcept;

/// Computes the FNV-1a 64 bit checksum of a text range.
[[nodiscard]] std::uint64_t fnv1a64_text(std::string_view text) noexcept;

/// Formats a checksum as sixteen lowercase hexadecimal characters.
[[nodiscard]] std::string format_checksum(std::uint64_t checksum);

/// Computes the checksum of one file. The file is read in fixed size
/// chunks; no allocation proportional to the file size occurs. Fails with
/// STORAGE_FAILURE when the file cannot be read.
[[nodiscard]] core::Result<std::uint64_t> fnv1a64_file(std::string_view path);

} // namespace genesis::data

#endif // GENESIS_DATA_CHECKSUM_HPP
