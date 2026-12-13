# ADR-012: Minimal internal test harness

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 19.1 requires unit, numerical, and integration testing,
and section 19.5 requires expected values with documented origins. IC23
section 14.2 discourages dependencies included for convenience when a
standard mechanism suffices. The founding document lists GoogleTest as a
candidate, not a requirement.

## Decision

The test suites use the minimal assertion framework in
`tests/support/test_framework.hpp`. It registers cases statically,
reports every failure with file, line, and case name, applies the
documented tolerance comparison for numbers, and returns a nonzero exit
code on any failure. CTest runs every suite in every build configuration.

## Consequences

1. Tests remain standard C++ and run under sanitizers without special
   runtime support.
2. The framework provides no parameterization or fixtures; the suites are
   written for that, which keeps the cases explicit and their origins
   visible.
3. The assertion macros are a recorded deviation from IC23 section 2.1:
   assertions require the file, the line, and the stringized condition of
   their call site, which only the preprocessor provides. The deviation
   is documented in the header of the framework itself and its scope is
   limited to the test assertions.
4. The static analysis of IC23 section 12.8 covers the test translation
   units as well. The macro expansion produces findings the hand written
   test cases cannot influence, so `tests/.clang-tidy` inherits every
   project check and disables exactly the five checks whose findings
   originate in the expanded macro code, each with its reason recorded
   in that file. The scope follows the assertion deviation above and is
   reevaluated with it at the v0.5 milestone.
5. A future move to a maintained framework is a mechanical change behind
   the suites themselves.
