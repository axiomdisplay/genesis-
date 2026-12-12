// GENESIS data: FNV-1a 64 bit checksum implementation.
//
// Reference: IETF Internet-Draft "The FNV Non-Cryptographic Hash
// Algorithm" (draft-eastlake-fnv). The constants are defined by that
// reference. This checksum detects accidental corruption only.

#include "genesis/data/checksum.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <fstream>
#include <ios>
#include <span>
#include <string>
#include <string_view>

#include "genesis/core/error.hpp"

namespace genesis::data {

namespace {

// FNV-1a 64 bit offset basis, from the reference specification.
constexpr std::uint64_t FNV_OFFSET_BASIS = 14695981039346656037ULL;
// FNV-1a 64 bit prime, from the reference specification.
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;
// File read chunk size. An explicit buffer size that bounds stack and heap
// use per read while keeping the read count low for large files.
constexpr std::size_t READ_CHUNK_BYTES = 65536;

/// Folds one byte range into a running FNV-1a value.
[[nodiscard]] std::uint64_t fnv1a64_extend(std::uint64_t checksum,
                                           std::span<const std::byte> bytes) noexcept {
    for (const std::byte byte : bytes) {
        checksum ^= static_cast<std::uint64_t>(byte);
        checksum *= FNV_PRIME;
    }
    return checksum;
}

} // namespace

std::uint64_t fnv1a64(std::span<const std::byte> bytes) noexcept {
    return fnv1a64_extend(FNV_OFFSET_BASIS, bytes);
}

std::uint64_t fnv1a64_text(std::string_view text) noexcept {
    // std::as_bytes is the standard facility for the object representation
    // view of a character range.
    return fnv1a64(std::as_bytes(std::span{text.data(), text.size()}));
}

std::string format_checksum(std::uint64_t checksum) {
    return std::format("{:016x}", checksum);
}

core::Result<std::uint64_t> fnv1a64_file(std::string_view path) {
    std::ifstream file{std::string{path}, std::ios::binary};
    if (!file.is_open()) {
        return std::unexpected(
            core::make_error(core::ErrorCode::STORAGE_FAILURE,
                             std::format("The file '{}' cannot be opened for reading.", path)));
    }
    std::uint64_t checksum = FNV_OFFSET_BASIS;
    // The chunk is a character buffer so the stream read needs no pointer
    // cast; std::as_bytes builds the byte view for the checksum.
    std::array<char, READ_CHUNK_BYTES> chunk{};
    while (file) {
        file.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        const std::streamsize read_bytes = file.gcount();
        if (read_bytes > 0) {
            checksum = fnv1a64_extend(
                checksum,
                std::as_bytes(std::span<char>{chunk.data(), static_cast<std::size_t>(read_bytes)}));
        }
        if (file.bad()) {
            return std::unexpected(
                core::make_error(core::ErrorCode::STORAGE_FAILURE,
                                 std::format("The file '{}' could not be read completely.", path)));
        }
    }
    return checksum;
}

} // namespace genesis::data
