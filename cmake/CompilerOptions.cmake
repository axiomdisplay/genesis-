# Compiler options for GENESIS.
#
# IC23 section 12.1: supported compiler families are GCC, Clang/LLVM, and
# MSVC. Only the pinned configuration in docs/user-guide/build-and-usage.md
# is supported in GENESIS 0.1.0; the build stops with an explicit message
# for every other compiler, so an untested toolchain is never silently
# given a warning set it may not honor.

function(genesis_apply_strict_warnings target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        message(FATAL_ERROR
            "MSVC is not a supported compiler for GENESIS 0.1.0. "
            "See docs/user-guide/build-and-usage.md for the supported toolchain.")
    endif()
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        message(FATAL_ERROR
            "The compiler '${CMAKE_CXX_COMPILER_ID}' is not supported by "
            "GENESIS 0.1.0; only GCC and Clang carry the tested warning set. "
            "See docs/user-guide/build-and-usage.md for the supported toolchain.")
    endif()
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
        -Wconversion
        -Wsign-conversion
        -Wshadow
        -Wformat=2
        -Wundef
        -Wdouble-promotion)
endfunction()
