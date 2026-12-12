# Sanitizer support for GENESIS validation builds.
#
# IC23 section 12.5: dedicated sanitizer builds are validation
# configurations, not performance benchmarks.
#
# Scope note: the execution layer is single threaded (ADR-011), so the
# ThreadSanitizer and MemorySanitizer configurations are not built for this
# version; they become relevant when threading is introduced. The Undefined
# configuration of GCC includes the float cast overflow check, which the
# step planning tests rely on for the rejected quotient cases.

include_guard()

set(GENESIS_SANITIZE
    ""
    CACHE STRING "Sanitizer configuration: off, address, undefined, or address+undefined")

if(GENESIS_SANITIZE STREQUAL "" OR GENESIS_SANITIZE STREQUAL "off")
    return()
endif()

if(NOT (GENESIS_SANITIZE STREQUAL "address"
        OR GENESIS_SANITIZE STREQUAL "undefined"
        OR GENESIS_SANITIZE STREQUAL "address+undefined"))
    message(FATAL_ERROR
        "GENESIS_SANITIZE must be one of: off, address, undefined, address+undefined")
endif()

add_compile_options("-fsanitize=${GENESIS_SANITIZE}" -fno-omit-frame-pointer -g)
add_link_options("-fsanitize=${GENESIS_SANITIZE}")
