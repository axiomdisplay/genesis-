# Build and usage

**Document ID:** USER-001
**Version:** 0.1
**Status:** Matches GENESIS 0.1.0

## Purpose

This document describes the supported build environment, the command line
interface, the exit codes, and the logging behavior. Only commands that are
implemented and tested appear here.

## Supported toolchain

| Component | Supported version |
|---|---|
| Compiler | GCC 14, the GNU Compiler Collection (tested with 14.2.0). |
| Standard library | The GNU standard library delivered with the pinned GCC 14 toolchain. |
| Language mode | ISO C++23, no compiler extensions. |
| Build system | CMake 3.25 or newer. |
| Operating system | Linux (tested on one x86 64 distribution). |
| Analysis | clang-tidy 18 and Cppcheck in the continuous integration workflow, with clang-format 18 for the formatting check. |
| Python | 3.10 or newer, only for the plotting example, which requires the matplotlib package. |

Other compilers are not tested for this version and carry no support
guarantee. The GCC and Clang compiler families carry the tested warning set;
the build stops with an explicit message for MSVC, as described under Build
configurations.

## Build configurations

The repository provides CMake presets. The GCC and Clang compiler families carry the tested warning set; the build stops with an explicit message for every other compiler, including MSVC:

| Preset | Purpose |
|---|---|
| `debug` | Debug symbols and assertions. |
| `release` | Optimization and link time optimization. |
| `asan` | AddressSanitizer validation build. |
| `ubsan` | UndefinedBehaviorSanitizer validation build. |

Build and test the release configuration:

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release
```

The sanitizer configurations are validation builds; they are not used for
performance measurements. Every preset treats compiler warnings as errors
with the warning set required by IC23 section 12.7.

## Commands

### `genesis --version`

Prints the software version. Exits with code 0.

### `genesis validate <config.toml>`

Parses and validates one configuration, prints the run plan, and performs
no simulation. Useful before submitting long runs.

### `genesis run <config.toml> [--output <path>] [--log-level <level>]`

Executes one experiment and writes the record described in
[output-format.md](output-format.md). The default output path is the
experiment name with the suffix `.genesis.json`. The command prints a
summary with the final energies in the units of the experiment.

### `genesis inspect <result.json>`

Loads a record and prints a summary: completion status, executed steps,
final diagnostics with unit labels, and provenance.

### `genesis export <result.json> --format csv [--output <path>]`

Writes the trajectory of a record as CSV, comma separated values. One row
holds one body at one sampled step. The columns are documented in
[output-format.md](output-format.md).

### `genesis benchmark gravity`

Runs the small deterministic benchmark cases of the founding specification.
Each case discards one warm up run and measures five repetitions, and the
command prints the software identity, the compiler and version, the build
type, the operating system, the target and the executing processor, the
thread count, the warm up and repetition policy, the timing method, and
the statistical summary line, followed by a table of the median and the
minimum wall clock seconds, the process CPU time, the time per step, the
steps per second, the bodies per second, the relative total energy drift,
the force evaluations, and the pair interactions of each body count. The
command states that the machine load during the measurement is recorded
by the operator alongside the numbers. Automated regression gating and
memory measurement are deferred with the recorded decision
[../decisions/ADR-015-benchmark-scope.md](../decisions/ADR-015-benchmark-scope.md).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Success. |
| 1 | Internal error. |
| 2 | Invalid configuration, invalid input, or unknown command line. |
| 3 | Unsupported schema version. |
| 4 | Numerical failure, including singular model input. |
| 5 | Storage failure. |
| 6 | Resource limit exceeded. |

A run that stops on its wall clock limit exits with code 6 and still
writes its record with the status `resource_limit_reached`.

## Logging

Records are written to standard error with the level, the component, and a
UTC timestamp. UTC is Coordinated Universal Time. The levels are ERROR, WARN, INFO, DEBUG, and TRACE. The
default level is INFO; TRACE is disabled unless selected. Numerical
diagnostics belong to the experiment record, not to the console stream;
the logger carries lifecycle events only.

## Reproducibility

For one build and one configuration, two runs produce identical trajectory
and diagnostics values; this is the bitwise level of GENESIS.md section
14.1 for the serial execution layer. Full record files differ only in the
start and end timestamps of the provenance and the wall clock seconds of
the run statistics, which measure the executed run. Rebuilding the
software, changing the compiler or
flags, or running a future version can change values within the documented
numerical behavior.

## Troubleshooting

| Symptom | Cause and action |
|---|---|
| Exit code 2 with a line number | The configuration violates the schema; the message names the line and the allowed keys. |
| Exit code 4 with coincident bodies | Two bodies occupy the same point in the exact model; change the initial conditions or use softening and record it. |
| Exit code 6 on run | The planned run exceeded a resource limit; the message names the limit and the configured value. |
| Exit code 3 | The file declares a schema version this software does not support. |
