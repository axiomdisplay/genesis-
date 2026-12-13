# Architecture overview

**Document ID:** ARCH-001
**Version:** 0.1
**Status:** Implemented for GENESIS 0.1.0

## Purpose

This document describes the components of GENESIS 0.1.0, their
responsibilities, and the allowed dependencies between them. It follows the
layer model of GENESIS.md section 5.

## Layers

GENESIS separates the scientific model from the numerical method, the
storage, and the user interface. The separation exists so that one concern
can change without rewriting the others.

| Layer | Namespace | Responsibility |
|---|---|---|
| Core | `genesis::core` | Error types, structured logging, software identity. |
| Math | `genesis::math` | Vectors and tolerance comparison. |
| Units | `genesis::units` | Unit conventions and display labels. |
| Physics | `genesis::physics::gravity` | Bodies, force law, diagnostics. |
| Numerical | `genesis::numerical` | Fixed step integrators. |
| Data | `genesis::data` | Configuration, output records, checksums. |
| Experiment | `genesis::experiment` | Run lifecycle and provenance. |
| Interface | command line | Commands and exit codes. |

The execution layer is a serial CPU backend in this version. The backend is
recorded in provenance as `cpu` with one thread; the configuration schema
accepts no other value.

## Dependency direction

Dependencies point toward stable foundations. Every layer may depend on
the core layer, which holds the shared error and logging contracts. Beyond
that, the allowed direction is:

1. Interface depends on experiment, data, numerical, physics, math, and
   units: the command line interface builds the benchmark cases through
   the model types of the physics and math layers.
2. Experiment depends on data, numerical, physics, and units.
3. Data depends on numerical, physics, units, and math.
4. Numerical depends on physics and math.
5. Physics depends on math and units.
6. Units and math depend on nothing beyond core.

No layer depends on the interface. The genesis library remains usable
without any command line component.

## Component responsibilities

### Math core

`genesis::math` provides the three component vector and the tolerance
policy. The vector is a value type with exact arithmetic operators and
finite value checks. Numerical comparison uses the documented policy
`|value - reference| <= atol + rtol * |reference|`.

### Units

`genesis::units` defines the SI and normalized conventions. A convention
carries the reference scales of normalized units and provides the display
labels. Normalized values never use SI labels.

### Physics module

The gravity module owns the model: body state, parameters, validation, the
direct pairwise force evaluator, and the diagnostics. The evaluator
performs one O(N^2) pass over the bodies, detects coincident bodies in the
exact model, and counts evaluations and pair interactions. Diagnostics
compute the conservation quantities of the recorded model configuration.

### Numerical engine

Three fixed step integrators share one stepping contract: mutate the body
state in place, delegate force evaluation to a caller supplied evaluator,
and report failures as values. Method metadata is exposed for
configuration and output, including order and structural properties that
hold for the exact implemented scheme.

### Data engine

The data engine parses the experiment configuration from a strict TOML
subset, validates the run plan against resource limits, serializes and
loads the JSON record, and computes file checksums. Loading treats files as
untrusted input: size and depth are bounded before parsing, and the
structure is validated before allocation proportional to body or sample
counts.

### Experiment engine

The runner executes one validated configuration: it advances the state,
samples the trajectory and diagnostics, enforces the wall clock limit, and
collects provenance. Failures inside a run become the completion status of
the record rather than process failures.

### Interface

The command line exposes `--version`, `validate`, `run`, `inspect`,
`export`, and `benchmark`. It maps every library error to a documented
exit code and writes structured logs to standard error.

## Storage and completion

Output files are written to a temporary path and renamed into place. A file
at its final path is therefore a completed write. The record itself carries
the completion status: `completed`, `numerical_failure`, or
`resource_limit_reached`. When a step fails while advancing the state, the
final state is absent from the record and the status explains why.

## Decisions

Decisions with alternatives are recorded in [../decisions/](../decisions/).
The current records cover the language baseline, the configuration format,
the output format, the dependency policy, the serial execution layer, the
test harness, the checksum algorithm, the body layout, and the benchmark
scope.
