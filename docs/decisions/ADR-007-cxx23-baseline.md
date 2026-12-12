# ADR-007: C++23 baseline

**Status:** Accepted
**Date:** 2026-12-13
**Supersedes:** GENESIS.md ADR-001 (C++20 proposal) for the implemented
code

## Context

GENESIS.md section 22.1 proposes C++20 as the language baseline and
records the decision as ADR-001 with status Proposed. The engineering
standard IC23 mandates ISO C++23 for every production component and
requires CMake to enforce the selected standard without silent fallback.
The two founding documents therefore conflict for the implementation, and
the conflict must be resolved explicitly rather than silently.

## Decision

GENESIS 0.1.0 is implemented in ISO C++23 with
`CMAKE_CXX_STANDARD 23`, `CMAKE_CXX_STANDARD_REQUIRED ON`, and
`CMAKE_CXX_EXTENSIONS OFF`. The implemented code uses the C++23 facilities
that provide direct value here: `std::expected` for error results and
formatted output through the standard formatting library.

## Consequences

1. The affected requirement is the proposed C++20 baseline of GENESIS.md
   section 22.1; this record supersedes it for the implemented code and
   the founding document should be updated at its next revision.
2. The reason is that IC23 is mandatory and universal for production
   components, and its toolchain rules are written for ISO C++23.
3. Compatibility: no source interface exists yet that constrains the
   choice; GENESIS.md itself states that no ABI stability is promised
   before version 1.0.
4. Tests: the full suite runs under the GCC 14 toolchain pinned in
   [../user-guide/build-and-usage.md](../user-guide/build-and-usage.md).
5. Documentation: the build guide names the standard and the toolchain.
6. A compiler version must not be declared supported without a passing
   conformance build; only GCC 14 is declared for this version.
