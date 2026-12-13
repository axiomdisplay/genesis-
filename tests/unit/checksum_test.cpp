// GENESIS unit tests: FNV-1a checksum.
//
// Expected values are the published test vectors of the FNV reference
// specification (draft-eastlake-fnv), which defines the algorithm.

#include "test_framework.hpp"

#include <cstdio>
#include <fstream>
#include <ios>
#include <string>

#include "genesis/core/error.hpp"
#include "genesis/data/checksum.hpp"

namespace {

GENESIS_TEST(checksum, published_vectors) {
    // Vectors from the FNV reference specification.
    GENESIS_CHECK(genesis::data::fnv1a64_text("") == 0xcbf29ce484222325ULL);
    GENESIS_CHECK(genesis::data::fnv1a64_text("a") == 0xaf63dc4c8601ec8cULL);
    GENESIS_CHECK(genesis::data::fnv1a64_text("foobar") == 0x85944171f73967e8ULL);
}

GENESIS_TEST(checksum, formatting) {
    GENESIS_CHECK(genesis::data::format_checksum(0xcbf29ce484222325ULL) == "cbf29ce484222325");
    GENESIS_CHECK(genesis::data::format_checksum(0) == "0000000000000000");
    GENESIS_CHECK(genesis::data::format_checksum(0xffffffffffffffffULL) == "ffffffffffffffff");
}

GENESIS_TEST(checksum, changes_with_input) {
    const std::string one = "genesis";
    const std::string two = "genesis!";
    GENESIS_CHECK(genesis::data::fnv1a64_text(one) != genesis::data::fnv1a64_text(two));
}

GENESIS_TEST(checksum, file_checksum_matches_text_checksum) {
    const std::string path = "fnv_test_input.txt";
    {
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        const std::string text = "foobar";
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    const auto checksum = genesis::data::fnv1a64_file(path);
    GENESIS_CHECK(checksum.has_value());
    if (checksum.has_value()) {
        GENESIS_CHECK(*checksum == genesis::data::fnv1a64_text("foobar"));
    }
    std::remove(path.c_str());
}

GENESIS_TEST(checksum, missing_file_is_a_storage_failure) {
    const auto checksum = genesis::data::fnv1a64_file("this_file_does_not_exist.txt");
    GENESIS_CHECK(!checksum.has_value());
    GENESIS_CHECK(checksum.error().code == genesis::core::ErrorCode::STORAGE_FAILURE);
}

} // namespace

GENESIS_TEST_MAIN()
