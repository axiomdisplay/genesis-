# Changelog

All notable changes to GENESIS are documented in this file. The format
follows Keep a Changelog and the project follows semantic versioning.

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
