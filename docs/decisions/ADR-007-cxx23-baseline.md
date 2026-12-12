# ADR-007: C++23 baseline

**Status:** Accepted
**Date:** 2026-12-13
**Supersedes:** the C++20 baseline proposed by GENESIS.md version 0.1.0
(ADR-001), since revised to C++23 by GENESIS.md version 0.2.0

## Context

GENESIS.md version 0.1.0 proposed C++20 as the language baseline
(section 22.1, ADR-001, status Proposed), while the engineering standard
IC23 mandates ISO C++23 for every production component. The founding
document settled the conflict with version 0.2.0, which names C++23 as
the primary implementation language. This record documents the
implementation decision and the earlier conflict resolution.

## Decision

GENESIS 0.1.0 is implemented in ISO C++23 with
`CMAKE_CXX_STANDARD 23`, `CMAKE_CXX_STANDARD_REQUIRED ON`, and
`CMAKE_CXX_EXTENSIONS OFF`. The implemented code uses the C++23 facilities
that provide direct value here: `std::expected` for error results and
formatted output through the standard formatting library.

## Consequences

1. The affected requirement was the proposed C++20 baseline of GENESIS.md
   section 22.1; GENESIS.md version 0.2.0 now specifies C++23, so this
   record and the founding document agree.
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
