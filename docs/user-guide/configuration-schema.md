# Configuration schema

**Document ID:** USER-002
**Version:** 0.1
**Status:** Matches GENESIS 0.1.0

## Purpose

This document defines the experiment configuration format: every key, its
type, its unit, its range, its default, and the behavior on invalid input.
The schema version is 0.1.

## Format

The format is a strict subset of TOML 1.0. The accepted syntax is:

1. Comments starting with `#` to the end of the line.
2. Single line table headers such as `[solver]`.
3. Array of tables headers `[[bodies]]`.
4. `key = value` assignments with bare keys.
5. Quoted strings with the escapes `\\`, `\"`, `\n`, and `\t`. Inside a
   string only the tab character may appear in raw form, as TOML 1.0
   requires; every other control character is rejected, because the four
   documented escapes cannot express it.
6. Integers in decimal notation without a leading plus, leading zeros,
   or digit separators.
7. Floating point numbers as accepted by the standard number conversion
   of the implementation, with a leading digit required; `inf` and `nan`
   text is rejected by the value rules.
8. Arrays of three numbers for vectors.

Every other TOML construct is rejected: multi line strings, literal
strings, dotted keys, inline tables, booleans, dates, nested arrays, and
digit separators. Unknown keys, duplicate keys, and duplicate tables are
rejected with the offending line number. Invalid values are never silently
replaced with defaults. The schema version is validated before any other
content, so a file that declares an unsupported version is always rejected
by its version, whatever else it contains.

## Keys

### Root keys

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `schema_version` | string | yes | none | MUST be `0.1`; any other value exits with the unsupported schema code. |
| `experiment_name` | string | yes | none | MUST NOT be empty. |
| `model` | string | yes | none | MUST be `gravity.newtonian_nbody`. |

### `[units]`

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `system` | string | yes | none | `si` or `normalized`. |
| `mass_scale` | number | yes for normalized | none | Positive and finite; one normalized mass unit in kilograms. |
| `length_scale` | number | yes for normalized | none | Positive and finite; one normalized length unit in metres. |
| `time_scale` | number | yes for normalized | none | Positive and finite; one normalized time unit in seconds. |

Scales are rejected for the `si` system, which uses unit scales.

### `[model.parameters]`

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `gravitational_constant` | number | yes | none | Finite and positive, in the declared units. |
| `softening_length` | number | no | `0.0` | Finite and not negative. A positive value changes the force law, is recorded in the output, and pairs with the consistent potential in the energy diagnostic. |

### `[solver]`

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `method` | string | no | `velocity_verlet` | `velocity_verlet`, `semi_implicit_euler`, or `explicit_euler`. |
| `time_step` | number | yes | none | Finite and positive. |
| `duration` | number | yes | none | Finite and not negative. |

### `[output]`

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `trajectory_interval` | integer | no | `1` | At least one; a sample is recorded every this many steps. |
| `diagnostics_interval` | integer | no | `1` | At least one. |
| `format` | string | no | `json` | Only `json` is implemented. |

### `[execution]`

| Key | Type | Required | Default | Rules |
|---|---|---|---|---|
| `backend` | string | no | `cpu` | Only `cpu` is implemented. |
| `precision` | string | no | `float64` | Only `float64` is implemented. |
| `threads` | integer | no | `1` | Only one thread; the execution layer is serial. |

### `[limits]`

All keys are optional and default to the values below. The limits are
safety bounds that reject a run before it allocates output memory; the
wall clock limit also stops a running experiment.

| Key | Type | Default | Rules |
|---|---|---|---|
| `max_bodies` | integer | `10000` | At least one. |
| `max_steps` | integer | `10000000` | At least one. |
| `max_output_samples` | integer | `1000000` | At least one; bounds the trajectory samples; the diagnostics samples are bounded through the output size estimate. |
| `max_wall_clock_seconds` | number | `600.0` | Finite and positive. |
| `max_output_file_bytes` | integer | `1073741824` | At least one. |

Every integer must be between 1 and 9007199254740992; the bound is the
exact integer range of the binary64 format used by the output numbers.

### `[[bodies]]`

At least one entry. Each entry holds:

| Key | Type | Required | Rules |
|---|---|---|---|
| `mass` | number | yes | Finite and strictly positive. |
| `position` | array of three numbers | yes | Every component finite. |
| `velocity` | array of three numbers | yes | Every component finite. |

## Derived plan

The parser computes the run plan and checks it against the limits:

1. Step count: `ceil(duration / time_step)` with a correction of four
   units in the last place, so an exact multiple of the step size does not
   plan one extra step. The decimal division of an exact multiple can
   round to either side of the true integer, so the correction snaps to
   the nearest integer in both directions.
2. Sample count: one initial sample, one sample per interval, and the
   final step when it is not on the interval.
3. Output size estimate: a fixed overhead of 8192 bytes, six bytes per
   character of the experiment name (the worst case of the JSON escaping,
   which writes up to six characters for one), 128 bytes plus 160 bytes per
   recorded body for every trajectory sample, 640 bytes for every
   diagnostics sample, and 512 bytes per body for the two state records,
   compared with `max_output_file_bytes`. The estimate bounds both the file
   and the in memory samples of a run.

Violations of the limits exit with the resource limit code before any
step is taken.

## Complete example

```toml
schema_version = "0.1"
experiment_name = "two_body_circular_reference"
model = "gravity.newtonian_nbody"

[units]
system = "normalized"
mass_scale = 1.0
length_scale = 1.0
time_scale = 1.0

[model.parameters]
gravitational_constant = 1.0
softening_length = 0.0

[solver]
method = "velocity_verlet"
time_step = 0.001
duration = 6.5

[output]
trajectory_interval = 10
diagnostics_interval = 50
format = "json"

[execution]
backend = "cpu"
precision = "float64"
threads = 1

[[bodies]]
mass = 0.5
position = [0.5, 0.0, 0.0]
velocity = [0.0, 0.5, 0.0]

[[bodies]]
mass = 0.5
position = [-0.5, 0.0, 0.0]
velocity = [0.0, -0.5, 0.0]
```
