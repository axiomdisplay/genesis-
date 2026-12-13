# Output format

**Document ID:** USER-003
**Version:** 0.1
**Status:** Matches GENESIS 0.1.0

## Purpose

This document defines the experiment output record, its schema versioning,
its completion semantics, and the CSV export. The output is a single JSON
document written by `genesis run`.

## Schema versioning

The record declares `"schema_version": "0.1"`. A reader rejects every other
value with the unsupported schema error and names both versions; it never
guesses the meaning of an unknown version. Schema changes will be
classified as compatible additions, deprecations, or breaking changes
before any new version is published.

## Completion semantics

The field `completion_status` holds one of:

| Value | Meaning |
|---|---|
| `completed` | All planned steps were executed. |
| `numerical_failure` | A step or a diagnostic failed; the detail names the cause. |
| `resource_limit_reached` | The wall clock limit stopped the run. |

The field `final_state` is present unless a step failed while advancing
the state. In that case the state is partially updated and cannot be
recorded; the last recorded trajectory sample shows the last consistent
state that was sampled.

Files are written to a temporary path and renamed into place, so a file at
its final path is a completed write. An interrupted run leaves at most a
temporary file.

## Record structure

The document has seven top level members, with `final_state` absent after a
failed step:

| Member | Content |
|---|---|
| `schema_version` | The schema version string. |
| `experiment` | Identity, build, units, parameters, solver, execution, provenance, limits, and diagnostic definitions. |
| `initial_state` | Masses, positions, and velocities before the first step. |
| `final_state` | The same at the last recorded step; absent after a failed step. |
| `trajectory` | Sampled states: step, time, positions, and velocities. |
| `diagnostics` | Sampled diagnostics: energies, momenta, separation, and acceleration. |
| `run_statistics` | Steps executed, end time, wall clock duration, force evaluations, and pair interactions. |

The `experiment` member carries the provenance required by GENESIS.md
section 14.2 for this version: software version, compiler, compiler
version, operating system, target processor, executing processor, git
commit, build type, backend, thread count, precision, solver
configuration, model parameters, unit convention with labels, input
checksum with the algorithm identifier, start and end timestamps,
completion status, and the effective resource limits. The target
processor field records the architecture the compiler targeted; the
executing processor field records the model of the processor that ran the
experiment as the operating system reports it, or the empty string where
the system exposes no model. The build uses no floating point relaxing
flags; the warning set and optimization settings are fixed by the build
guide, so no flag depends on the operator.

Numbers are written in the shortest representation that round trips
exactly. A save and load cycle therefore reproduces every stored value bit
for bit, which the round trip test asserts.

## Nested members of the experiment object

| Member | Content |
|---|---|
| `experiment.build` | Compiler, compiler version, operating system, target processor, executing processor, git commit, build type. |
| `experiment.units` | System, reference scales, and display labels. |
| `experiment.model_parameters` | Gravitational constant and softening length. |
| `experiment.solver.properties` | Order, fixed step, symplectic, time reversible, explicit, local error estimate, problem class, limitations. |
| `experiment.execution` | Backend, threads, precision. |
| `experiment.provenance` | Input checksum, algorithm, timestamps, reproducibility target, reduction policy, floating point flags, completion. |
| `experiment.resource_limits` | The effective limits of the run. |
| `experiment.diagnostics_definitions` | Name, formula, assumptions, and units of every diagnostic. |

Boolean valued members are encoded as the strings `true` and `false`, so
the format contains only objects, arrays, strings, and numbers.

The loader validates the structure of the whole record before it builds
the in memory values: every member of the table above must be present,
including the output only members such as the unit labels, the solver
properties, the diagnostics definitions, and the trajectory masses, and
the reader additionally rejects raw control characters in strings and
duplicate object member names, as RFC 8259 requires.

## Reading and writing behavior

Each diagnostics sample performs one additional force evaluation beyond
the integration itself; this keeps the diagnostics meaning independent of
the stepping method. The count appears in `run_statistics`.

The temporary file name carries a timestamp suffix, but concurrent runs
must not target the same output path: the last writer wins and a reader
between rename and write completion may see either result. The rename is
atomic against readers on the supported platforms; durability against
power loss depends on the platform and is not claimed.

## Diagnostics definitions

The record embeds the definition of every diagnostic quantity: its name,
formula, assumptions, and units in the labels of the experiment
convention. A reader of the file needs no external document to interpret
the numbers.

## Reproducibility contract

Following GENESIS.md section 14.4, the record states the reproducibility
target of the run and the numerical behavior of reductions. For this
version the target is repeatability for the same executable and hardware,
and the reduction policy is the serial fixed order evaluation of one
thread. The floating point flags field is `none`: the build enables no
relaxing transformations. Validation comparisons therefore use tolerance
based agreement, with bitwise identity applying to repeated runs of one
build.

## Checksums

The provenance holds the checksum of the configuration file and the
algorithm identifier `fnv1a64`. FNV is the Fowler Noll Vo family of
non cryptographic checksums; this version uses the FNV-1a function with a
64 bit state. The checksum follows the published FNV reference
specification and detects accidental corruption only.

## Reproducibility levels

For one build and one configuration, the trajectory and diagnostics values
of two runs are identical; only the timestamps differ. This is the bitwise
level of GENESIS.md section 14.1 for the serial execution layer of one
build. Scientific reproducibility requires independent implementations and
is not claimed here.

## CSV export

`genesis export --format csv` writes one row per recorded body per sampled
step with the columns:

```text
step,time,body_index,mass,position_x,position_y,position_z,
velocity_x,velocity_y,velocity_z
```

Numbers are written with 17 significant digits. The export is a view of
the record; the JSON document remains the authoritative format.

## Reading the record from Python

The record is JSON and can be read with any JSON library. The plotting
example `examples/python/plot_experiment.py` reads the trajectory, the
diagnostics, and the unit labels, and labels its figures with the
experiment identity.
