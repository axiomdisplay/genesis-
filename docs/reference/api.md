# GENESIS API reference

**Document ID:** GENESIS-REFERENCE-API
**Version:** 0.1.0
**Status:** Living reference
**Date:** 2026-12-13

The public interface of the GENESIS library is the public header tree
under `include/genesis/`. Every header documents its own contract in its
doc comments: ownership, lifetime, thread safety, and the normative
references. This page is the module map of that tree; the doc comments
remain the normative reference, and a generated reference with cross
links is deferred until the toolchain of a later phase produces it.

## Core

| Header | Purpose |
|---|---|
| `genesis/core/error.hpp` | Error category values, the `Result` and `VoidResult` aliases, and the command line exit code mapping. |
| `genesis/core/log.hpp` | The five level structured logger of GENESIS section 18.3. |
| `genesis/core/version.hpp` | Software, schema, and model version identifiers; the build identity and the executing processor model for provenance. |

## Math

| Header | Purpose |
|---|---|
| `genesis/math/vec3.hpp` | The three component vector of the state representation. |
| `genesis/math/tolerance.hpp` | The scale aware comparison policy and the relative error helper of GENESIS section 7.4. |

## Units

| Header | Purpose |
|---|---|
| `genesis/units/units.hpp` | Unit conventions, reference scales, validation, and the display labels of GENESIS section 8. |

## Physics

| Header | Purpose |
|---|---|
| `genesis/physics/gravity/model.hpp` | The `Body` state type and the gravity model parameters with their validation. |
| `genesis/physics/gravity/force.hpp` | The direct pairwise force evaluator with its complexity contract and counters. |
| `genesis/physics/gravity/diagnostics.hpp` | The diagnostics snapshot, its computation, and the embedded definitions with assumptions and units. |

## Numerical

| Header | Purpose |
|---|---|
| `genesis/numerical/integrators.hpp` | The three fixed step integrators, their properties, and the single step entry point. |

## Data

| Header | Purpose |
|---|---|
| `genesis/data/config.hpp` | The validated experiment configuration, the resource limits, and the configuration parser of the documented TOML subset. |
| `genesis/data/output.hpp` | The output record model, the JSON writer, the validating loader, and the CSV export. |
| `genesis/data/checksum.hpp` | The FNV-1a 64 bit checksum over configuration text and files. |

## Experiment

| Header | Purpose |
|---|---|
| `genesis/experiment/runner.hpp` | The experiment runner that ties configuration, execution, and the output record together. |

## Usage

The command line interface in `apps/genesis-cli/main.cpp` is the single
executable consumer of the library. The Python interface of the founding
roadmap is scheduled for a later phase and does not exist yet; the plotting
example under `examples/python/` reads the output format directly.
