# GENESIS Gravity Lab

GENESIS is a scientific computing platform for defining, executing,
inspecting, and reproducing computational experiments. This repository
contains the first reference module: Newtonian gravitational N body
dynamics, built on shared infrastructure for vectors, units, integration,
experiment configuration, and structured output.

The founding specification is [GENESIS.md](<GENESIS.md>). The engineering
rules for the implementation are [IC23 standard.md](<IC23 standard.md>) and
[Documentation Standard.md](<Documentation Standard.md>).

## Status

Version 0.1.0 is the first usable prototype, Gravity Lab. It can represent
bodies, compute Newtonian accelerations, advance systems with a documented
fixed step integrator, track conservation diagnostics, export trajectories
with provenance, and reload experiments from saved configuration.

A version number is not evidence of scientific validity. The model and its
intended use have their own validation statement in
[docs/science/gravity-model.md](docs/science/gravity-model.md).

## Build

The supported toolchain is GCC 14, the GNU Compiler Collection, with CMake
3.25 or newer on Linux. Other compilers are not tested for this version.

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release
```

The complete build description, including validation builds with
sanitizers, is in
[docs/user-guide/build-and-usage.md](docs/user-guide/build-and-usage.md).

## Quick start

```sh
./build/release/genesis-cli validate examples/gravity/two_body.toml
./build/release/genesis-cli run examples/gravity/two_body.toml
./build/release/genesis-cli inspect two_body_circular_reference.genesis.json
python3 examples/python/plot_experiment.py two_body_circular_reference.genesis.json
```

The plotting example requires the matplotlib package for Python; the
engine itself has no Python dependency.

The `run` command writes an experiment record that documents the model,
the units, the integrator, the build, and every diagnostic definition.
A result can therefore be interpreted without access to the original
machine.

## Commands

| Command | Purpose |
|---|---|
| `genesis --version` | Print the software version. |
| `genesis validate <config.toml>` | Check a configuration without running it. |
| `genesis run <config.toml>` | Execute one experiment and write the record. |
| `genesis inspect <result.json>` | Print a summary of a saved record. |
| `genesis export <result.json> --format csv` | Write the trajectory as CSV, comma separated values. |
| `genesis benchmark gravity` | Run the deterministic benchmark cases. |

Every command documents its exit codes in
[docs/user-guide/build-and-usage.md](docs/user-guide/build-and-usage.md).

## Documentation

| Document | Content |
|---|---|
| [Architecture overview](docs/architecture/overview.md) | Layers and component responsibilities. |
| [Gravity model](docs/science/gravity-model.md) | Equations, assumptions, validation statement. |
| [Velocity Verlet](docs/numerical-methods/velocity-verlet.md) | Default integrator and its properties. |
| [Build and usage](docs/user-guide/build-and-usage.md) | Toolchain, commands, exit codes, logging. |
| [Configuration schema](docs/user-guide/configuration-schema.md) | Every configuration key and its rules. |
| [Output format](docs/user-guide/output-format.md) | Record structure and schema versioning. |
| [API reference](docs/reference/api.md) | Module map of the public headers. |
| [Testing](docs/developer-guide/testing.md) | Test strategy and how to run it. |
| [Decisions](docs/decisions/README.md) | Architecture decision records. |

## Scope boundaries

The gravity module is the first domain. Other scientific domains, parallel
execution, GPU backends, and Python bindings are future work described in
the roadmap of GENESIS.md; none of them is implemented in this version.

## License

Apache License 2.0. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
