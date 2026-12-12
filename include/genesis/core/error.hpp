// GENESIS core: error type shared by library boundaries.
//
// Expected runtime failures are reported through std::expected values that
// carry this error type, as preferred by IC23 section 10.2 and required by
// the GENESIS section 17.2 error handling strategy. Exceptions are not
// thrown by the library.

#ifndef GENESIS_CORE_ERROR_HPP
#define GENESIS_CORE_ERROR_HPP

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace genesis::core {

/// Error categories used by the library. The values are also mapped to the
/// documented command line exit codes.
enum class ErrorCode : std::uint8_t {
    /// Configuration content is malformed or violates the schema.
    INVALID_CONFIGURATION,
    /// The schema version of a file is not supported by this software.
    UNSUPPORTED_SCHEMA,
    /// Input violates the documented model contract, such as a non positive
    /// mass or a non finite position.
    INVALID_INPUT,
    /// Two bodies occupy the same point in the exact point mass model.
    COINCIDENT_BODIES,
    /// A computed value is not finite, which indicates a numerical failure.
    NON_FINITE_RESULT,
    /// A file cannot be read, parsed as an output record, or written.
    STORAGE_FAILURE,
    /// A configured resource limit is exceeded.
    RESOURCE_LIMIT_EXCEEDED,
    /// An invariant that should hold unconditionally was violated.
    INTERNAL_ERROR,
};

/// An error value with a human readable explanation. Messages are complete
/// sentences and name the offending value where known.
struct Error {
    ErrorCode code{ErrorCode::INTERNAL_ERROR};
    std::string message;
};

/// Result type for operations that can fail at run time.
template <typename T> using Result = std::expected<T, Error>;

/// Result type for operations that return no value on success.
using VoidResult = std::expected<void, Error>;

/// Builds an error value.
[[nodiscard]] inline Error make_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

/// Stable identifier for an error category, used in structured logs.
[[nodiscard]] constexpr std::string_view error_code_id(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::INVALID_CONFIGURATION:
        return "invalid_configuration";
    case ErrorCode::UNSUPPORTED_SCHEMA:
        return "unsupported_schema";
    case ErrorCode::INVALID_INPUT:
        return "invalid_input";
    case ErrorCode::COINCIDENT_BODIES:
        return "coincident_bodies";
    case ErrorCode::NON_FINITE_RESULT:
        return "non_finite_result";
    case ErrorCode::STORAGE_FAILURE:
        return "storage_failure";
    case ErrorCode::RESOURCE_LIMIT_EXCEEDED:
        return "resource_limit_exceeded";
    case ErrorCode::INTERNAL_ERROR:
        return "internal_error";
    }
    return "internal_error";
}

/// Command line exit codes, the documented contract of GENESIS section
/// 18.2 and docs/user-guide/build-and-usage.md.
inline constexpr int EXIT_SUCCESS_CODE = 0;
inline constexpr int EXIT_INTERNAL_ERROR_CODE = 1;
inline constexpr int EXIT_INVALID_INPUT_CODE = 2;
inline constexpr int EXIT_UNSUPPORTED_SCHEMA_CODE = 3;
inline constexpr int EXIT_NUMERICAL_FAILURE_CODE = 4;
inline constexpr int EXIT_STORAGE_FAILURE_CODE = 5;
inline constexpr int EXIT_RESOURCE_LIMIT_CODE = 6;

/// Command line exit code for an error category. The mapping is documented
/// in docs/user-guide/build-and-usage.md and follows GENESIS section 18.2.
[[nodiscard]] constexpr int exit_code_for(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::INVALID_CONFIGURATION:
    case ErrorCode::INVALID_INPUT:
        return EXIT_INVALID_INPUT_CODE;
    case ErrorCode::UNSUPPORTED_SCHEMA:
        return EXIT_UNSUPPORTED_SCHEMA_CODE;
    case ErrorCode::NON_FINITE_RESULT:
    case ErrorCode::COINCIDENT_BODIES:
        return EXIT_NUMERICAL_FAILURE_CODE;
    case ErrorCode::STORAGE_FAILURE:
        return EXIT_STORAGE_FAILURE_CODE;
    case ErrorCode::RESOURCE_LIMIT_EXCEEDED:
        return EXIT_RESOURCE_LIMIT_CODE;
    case ErrorCode::INTERNAL_ERROR:
        return EXIT_INTERNAL_ERROR_CODE;
    }
    return EXIT_INTERNAL_ERROR_CODE;
}

} // namespace genesis::core

#endif // GENESIS_CORE_ERROR_HPP
