# Changelog

All notable changes to GENESIS are documented in this file. The format
follows Keep a Changelog (https://keepachangelog.com/) and the project
follows semantic versioning (https://semver.org/).

## 0.1.0 of 2026-12-13

### Added

1. Newtonian gravitational N body model with direct pairwise force
   evaluation and optional softening, with coincident body detection in
   the exact model.
2. Fixed step integrators: velocity Verlet as the default, and semi
   implicit and explicit Euler as comparison methods, with documented
   properties.
3. Conservation diagnostics: total mass, linear and angular momentum,
   kinetic, potential, and total energy, minimum pairwise separation, and
   maximum acceleration, each with a recorded definition, assumptions, and
   units.
4. Experiment configuration in a strict, versioned TOML subset with full
   validation, resource limits, and a run plan.
5. Experiment output as a versioned JSON record with provenance, embedded
   diagnostic definitions, and completion status.
6. Command line: `--version`, `validate`, `run`, `inspect`, and
   `export --format csv`, with documented exit codes and structured
   logging.
7. Unit, numerical, and integration test suites, including analytic
   reference cases, observed convergence order, time reversal, force
   transformations, serialization round trips, and command line behavior.
8. Examples: two body circular reference orbit, three body figure eight
   orbit, and a Python plotting script for saved records.
9. Documentation: model and method pages, architecture overview, build and
   usage guide, configuration and output schemas, testing guide, and
   architecture decision records.
10. Benchmark command with deterministic small cases, and static analysis
   through clang-tidy and Cppcheck in the continuous integration workflow.

### Fixed

1. Step planning now snaps to the nearest integer within four units in the
   last place in both directions, so a duration that is an exact decimal
   multiple of the time step no longer plans one step too many.
2. A body entry that omits its mass, position, or velocity key is rejected
   instead of silently carrying the default value.
3. The output size estimate accounts for the fixed size of every
   trajectory sample and for every diagnostics sample, so the configured
   output size limit bounds the record again.
4. The string grammar of the configuration rejects unescaped quotes
   inside a quoted value and integers with leading zeros, matching the
   documented TOML subset.
5. The diagnostics evaluation computes the potential energy and the
   minimum pairwise separation in one pass over the body pairs, and the
   force evaluation counters record accepted work only.
6. The static analysis configuration now enables the memory safety,
   bounds safety, exception safety, include correctness, magic number,
   recursion, and portability checks, with one line scoped exception per
   affected site instead of global exclusions, and every header uses
   standard include guards instead of the pragma extension.
7. The output size estimate counts the escaped form of the experiment
   name and the true serialized size of a diagnostics sample, so the
   configured limit bounds the record for every accepted configuration.
8. The schema version gates the whole configuration parse: a file that
   declares an unsupported version is always rejected by its version,
   whatever other content it carries.
9. The configuration string grammar and the record reader reject raw
   control characters, and the reader rejects duplicate object member
   names, both required by their reference grammars.
10. The record loader validates the complete documented structure,
    including the output only members: the unit labels, the solver
    properties, the diagnostics definitions, and the trajectory masses.
11. The provenance record adds the executing processor model where the
    operating system reports one, next to the compile time target.
12. The benchmark command reports its repetitions, warm up policy, timing
    method, and statistical summary, and records the process CPU time,
    the time per step, the bodies per second, and the relative energy
    drift of every case, as the claim content list of the founding
    specification requires.
13. The static analysis covers the test suites as well: the test
    configuration records the harness exclusions, and the suites name
    their fixture constants and compare sample lists pairwise.
14. The command line interface uses the shared exit code constants of
    the core error module, the run plan and the sample reserve share one
    counter, and the compiler gate rejects every unsupported compiler
    family with an explicit message.
15. Release builds enable link time optimization without a preset as
    well, matching the documented preset behavior.
16. The command line rejects extra arguments after `--version` and
    explicitly empty `--output` and `--log-level` values with the invalid
    input code, instead of silently ignoring them or writing the default
    location.
17. The record reader detects duplicate object member names through a
    hash set, so loading a record with one wide object stays linear in
    the input size; the previous scan was quadratic in the member count
    and let an accepted size file consume unbounded processor time.
18. The configuration string grammar rejects the raw delete character
    U+007F as TOML 1.0 requires, and a malformed line before the version
    declaration no longer stops the schema gate: a file that declares an
    unsupported version is rejected by that version, whatever else it
    contains.
