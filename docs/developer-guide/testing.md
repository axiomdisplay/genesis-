# Testing

**Document ID:** DEV-001
**Version:** 0.1
**Status:** Matches GENESIS 0.1.0

## Purpose

This document describes the test suites of GENESIS, what each one verifies,
and how to run them. The strategy follows GENESIS.md section 19.

## Suites

| Test binary | Suite | Scope |
|---|---|---|
| `genesis-unit-math` | Unit | Vector arithmetic, norms, tolerance policy. |
| `genesis-unit-units` | Unit | Conventions, validation, labels. |
| `genesis-unit-config` | Unit | Parsing, schema rules, validation, limits. |
| `genesis-unit-force` | Unit | Two body force, symmetry, transforms, softening. |
| `genesis-unit-diagnostics` | Unit | Energies, momenta, separation, definitions. |
| `genesis-unit-json` | Unit | Serialization, round trips, malformed input. |
| `genesis-unit-checksum` | Unit | Published checksum vectors. |
| `genesis-numerical-orbit` | Numerical | Reference orbits and energy behavior. |
| `genesis-numerical-convergence` | Numerical | Observed order and time reversal. |
| `genesis-numerical-properties` | Numerical | Translation, rotation, net force, finiteness. |
| `genesis-integration-roundtrip` | Integration | Full run, save, load, provenance, determinism. |
| `genesis-integration-cli` | Integration | Command line exit codes and outputs. |

Every suite runs through CTest in every build configuration:

```sh
ctest --test-dir build/release --output-on-failure
```

## Expected values

Every expected value is analytic and its origin is stated in the case
comment. Values copied from a previous run of the implementation are not
used as ground truth, as required by GENESIS.md section 19.5. Numerical
comparisons use the documented tolerance policy, and every tolerance is
justified in the case that uses it.

## Verification matrix

The suites implement the verification matrix of GENESIS.md section 20.1:

| Requirement | Covered by |
|---|---|
| Two body force against analytic values | `force.two_body_acceleration` |
| Equal and opposite pair forces | `force.net_internal_force_is_zero` |
| Circular orbit | `orbit.circular_orbit_closes_after_one_period` |
| Step refinement | `convergence.velocity_verlet_is_second_order` and the Euler order cases |
| Energy monitoring | `orbit.verlet_energy_stays_bounded_over_long_run` |
| Time reversal | `convergence.velocity_verlet_is_time_reversible` |
| Rotation transform | `properties.rotation_covariance` |
| Translation transform | `properties.translation_invariance` |
| Serialization round trip | `roundtrip.run_save_load_compare` |
| Provenance fields | `roundtrip.provenance_fields_are_present` |
| Kepler orbit | `orbit.kepler_periapsis_returns_after_one_period` |
| Softened model consistency | `force.softened_acceleration_at_nonzero_distance` and the softened orbit and potential cases |

## Numerical test conventions

1. Convergence is measured at a fixed evaluation time that is not a period
   multiple, where the leading error term of every method is visible.
2. The pseudo random property states use a fixed seed of the standard 64
   bit Mersenne Twister; the asserted properties hold for any valid state.
3. The time reversal case flips velocities after a forward run, which keeps
   the step size positive while testing the self adjoint property.

## Coverage outside the suites

The Appendix B row for Python, a run through Python agreeing with the C++
reference, is not implemented in this version: the Python interface is
Phase 5 of the roadmap. The plotting example covers the plotting path of
that row. The analytic cases of the suites also serve as the regression
references of the project until dedicated regression fixtures exist.

## Command line tests

The command line interface (CLI) suite invokes the built command through
the process interface and checks the documented exit codes. It requires a
POSIX host, which is part of the declared test environment of this version.

## Static analysis

The static analysis requirement of IC23 section 12.8 is implemented by six
mechanisms, all enforced in the continuous integration workflow:

| Requirement | Implementation |
|---|---|
| clang-tidy | The pinned clang-tidy 18 run of the workflow, with every check family enabled except the six documented convention exclusions of `.clang-tidy`. |
| Clang Static Analyzer | The `clang-analyzer-*` family inside the same clang-tidy configuration. |
| Cppcheck | The pinned Cppcheck run of the workflow over include, src, and apps. |
| Compiler diagnostics | The warning set of IC23 section 12.7 with warnings as errors, applied to every target by cmake/CompilerOptions.cmake. |
| Dependency scanning | The dependency scan job, which fails when a build script acquires a dependency or a source includes a third party header; the core has none (ADR-010). |
| Automated formatting | The clang-format 18 check of the workflow over every header and source. |

The clang-tidy configuration enables memory safety, bounds safety, exception
safety, include correctness, magic number, recursion, and portability checks
by default. Every deviation from a specific check is a line scoped NOLINT
at the affected site together with the invariant that justifies it; the
only global exclusions are the six coding convention choices documented in
`.clang-tidy`. The exact tool version matters because the wildcard groups
resolve to the checks of the installed release: pin the version before
interpreting a result, and inspect the resolved check list with
`clang-tidy --list-checks --config-file=.clang-tidy`.

```sh
shopt -s globstar
clang-tidy -p build/release --warnings-as-errors='*' src/**/*.cpp \
    apps/genesis-cli/main.cpp
cppcheck --enable=warning,style,performance,portability --inline-suppr \
    --error-exitcode=1 --std=c++23 -I include \
    --suppress=missingIncludeSystem \
    --suppress=passedByValue:include/genesis/math/vec3.hpp include src apps
```

The Cppcheck suppression of missingIncludeSystem covers system headers that
the compiler and clang-tidy already model, and the passedByValue
suppression covers the three component vector, whose 24 byte trivially
copyable value is a documented, deliberate choice.

## Validation builds

Sanitizer configurations run the same suites:

```sh
cmake --preset asan && cmake --build --preset asan
ctest --test-dir build/asan --output-on-failure
cmake --preset ubsan && cmake --build --preset ubsan
ctest --test-dir build/ubsan --output-on-failure
```

The continuous integration workflow runs the release configuration and
both sanitizer configurations on every push to the main branch and on
every pull request.

## Test framework

The suites use a small assertion framework in `tests/support/` that
registers cases statically, reports every failure with file and line, and
returns a nonzero exit code when any case fails. A test cannot be deleted
because it exposes a defect; failures are fixed or the defect is recorded.
