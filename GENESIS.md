# GENESIS

## Founding Architecture, Scientific Requirements, and Development Specification

**Document ID:** GENESIS-FOUNDATION-001\
**Version:** 0.1.0\
**Status:** Founding technical specification; proposed architecture\
**Date:** 2026-12-12\
**Repository target:** `genesis-engine`\
**Primary implementation language:** C++20\
**Primary experiment interface:** Python\
**Initial scientific domain:** Newtonian gravitational N-body dynamics\
**License proposal:** Apache-2.0, subject to dependency and contributor
review

> **Purpose:** Define the scientific, mathematical, architectural,
> software, testing, data, performance, and governance foundations for
> GENESIS. This is a design contract and development plan, not a claim
> that the described capabilities have already been implemented or
> scientifically validated.

------------------------------------------------------------------------

# Document control

## How to read this specification

GENESIS is intended to become a long-lived open-source scientific
computing platform. This document is deliberately explicit about
boundaries between established science, project design choices, and
research ambitions.

The following labels are used:

-   **Established:** a method, equation, or engineering practice with
    established literature or mature implementations.
-   **Proposed:** a design decision selected for GENESIS. It may change
    through a recorded architecture decision.
-   **Research:** an idea requiring investigation, experiments, domain
    expertise, and independent validation.
-   **Deferred:** intentionally excluded from the current implementation
    scope.

The words **MUST**, **MUST NOT**, **SHOULD**, **SHOULD NOT**, and
**MAY** are normative requirements. They express project requirements,
not scientific facts.

## Specification maintenance

This file is the founding document, not a substitute for focused
source-code documentation. As the project grows, implementation details
should be linked from here and maintained close to their code. A change
to a scientific equation, numerical method, data format, public API, or
compatibility promise requires review and a changelog entry.

A proposed change MUST identify:

1.  The affected requirement or design decision.
2.  The reason for the change.
3.  Scientific or engineering evidence.
4.  Compatibility consequences.
5.  Tests required to establish correctness.
6.  Documentation requiring updates.

## Table of contents

1.  Executive summary
2.  Mission, vision, goals, and non-goals
3.  Scientific integrity principles
4.  Product scope and release boundaries
5.  System architecture
6.  Repository and module organization
7.  Mathematical foundation
8.  Physical units and quantity semantics
9.  Initial physics domain: Newtonian N-body dynamics
10. Numerical methods and solver policy
11. Numerical error and stability policy
12. Compute architecture
13. Data model and experiment format
14. Reproducibility and provenance
15. Visualization and user interfaces
16. Python interface
17. Public C++ API principles
18. Configuration and command-line interface
19. Testing strategy
20. Verification, validation, and uncertainty quantification
21. Benchmarking and performance engineering
22. Build, packaging, and dependency policy
23. Security, reliability, and resource limits
24. Documentation and scientific communication
25. Governance and contribution process
26. Roadmap and milestones
27. Initial prototype acceptance criteria
28. Risks and mitigations
29. Research directions
30. Glossary
31. References and technical resources
32. Architecture decision records
33. Appendices: equations, schemas, test matrix, and checklists

------------------------------------------------------------------------

# 1. Executive summary

GENESIS is a proposed open-source scientific computing platform for
defining, executing, inspecting, validating, and reproducing
computational experiments.

The first implementation will focus on Newtonian gravitational N-body
dynamics. This is a deliberately bounded starting domain that exercises
important foundations: vector mathematics, physical units, pairwise
interactions, ordinary differential equations, numerical integration,
conservation diagnostics, scientific data storage, visualization, and
verification.

The gravitational engine is not the final product. It is the first
reference scientific module built on shared infrastructure.

The long-term platform is intended to support multiple scientific
domains through reusable capabilities:

-   Mathematical primitives and physical quantities.
-   Numerical algorithms and solver interfaces.
-   Scientific model definitions.
-   CPU execution and, later, GPU execution.
-   Experiment configuration and orchestration.
-   Structured output and provenance.
-   Visualization and analysis.
-   Verification, validation, and uncertainty workflows.
-   A documented extension model for future scientific modules.

GENESIS will not attempt to invent every numerical method or replace
mature scientific libraries without a clear technical reason. It will
integrate established components where appropriate, implement
project-specific components where they create clear value, and maintain
explicit boundaries between third-party dependencies and GENESIS-owned
abstractions.

## 1.1 Mission

Build an extensible scientific simulation environment in which a
researcher can define a model, select a numerical method, execute an
experiment, inspect numerical behavior, preserve provenance, and
reproduce the experiment.

## 1.2 Vision

Over time, GENESIS should become a platform for computational
experiments across selected areas of physics and applied mathematics.

Potential future domains include:

-   Classical mechanics and celestial dynamics.
-   Electromagnetism.
-   Continuum mechanics.
-   Fluid dynamics.
-   Heat transfer.
-   Wave propagation.
-   Selected quantum-mechanical models.
-   Dynamical systems and nonlinear phenomena.
-   Scientific machine learning and surrogate modeling.

These domains are not promised for version 1.0. Each requires its own
mathematical formulation, numerical methods, validation references, and
domain expertise.

## 1.3 What GENESIS is

GENESIS is:

-   A scientific software platform.
-   A modular simulation engine.
-   A numerical-methods environment.
-   An experiment and data-provenance system.
-   A framework for independently testable scientific models.
-   An open-source project designed for external review and
    contribution.

## 1.4 What GENESIS is not

GENESIS is not initially:

-   A universal solver for every physical equation.
-   A replacement for all of CERN's software.
-   A new programming language.
-   A general-purpose operating system.
-   An autonomous scientist.
-   A claim of new physical laws.
-   A substitute for experimental evidence.
-   A guarantee that numerical stability implies physical validity.
-   A promise of superiority over specialized scientific software.

## 1.5 Design thesis

The most important architectural decision is to separate the scientific
model from the numerical method, execution backend, storage format, and
visualization layer.

A physics model should express what is being modeled. A solver should
express how its equations are advanced or solved. An execution backend
should express where and how computations run. Storage should preserve
inputs and outputs. Visualization should interpret results without
silently changing them.

This separation makes the project extensible and testable.

------------------------------------------------------------------------

# 2. Mission, vision, goals, and non-goals

## 2.1 Primary goals

### G-001: Scientific transparency

Every implemented scientific model MUST document:

-   Equations being solved.
-   Variables and units.
-   Assumptions and approximations.
-   Applicable physical regime.
-   Numerical method.
-   Known limitations.
-   Reference solutions or validation evidence.

### G-002: Numerical integrity

Numerical algorithms MUST have documented accuracy, stability,
convergence, and applicability considerations appropriate to their
intended use.

### G-003: Reproducibility

An experiment MUST preserve sufficient configuration and provenance to
identify how it was produced. The project MUST distinguish exact bitwise
reproducibility from scientific reproducibility within a stated
tolerance.

### G-004: Extensibility

A new scientific model SHOULD be implementable without rewriting
unrelated storage, visualization, or execution infrastructure.

### G-005: Measurable performance

Performance claims MUST be supported by reproducible benchmarks. A
benchmark MUST state hardware, software build, problem size, precision,
configuration, and measurement procedure.

### G-006: Accessible experimentation

Python SHOULD provide a productive interface for creating experiments,
inspecting data, and plotting results without requiring users to
implement performance-critical kernels in Python.

### G-007: Open development

The project SHOULD maintain public issue tracking, contribution
guidelines, tests, release notes, design decisions, and scientific
references.

## 2.2 Non-goals for the first release

The first release will not attempt to provide:

-   General-relativistic N-body dynamics.
-   Full cosmological simulation.
-   Molecular dynamics.
-   General-purpose computational fluid dynamics.
-   A production finite-element platform.
-   Quantum chemistry.
-   A distributed cluster scheduler.
-   Multi-GPU execution.
-   An autonomous hypothesis-generation system.
-   A custom graphical desktop application.
-   A custom GPU programming language.

These are possible future directions, not prerequisites for a credible
first release.

## 2.3 Release success criteria

### v0.1: Gravity Lab

The first prototype is successful when it can:

1.  Build on a documented supported environment.
2.  Represent bodies with mass, position, and velocity.
3.  Compute Newtonian gravitational accelerations.
4.  Advance a system using a documented fixed-step integrator.
5.  Run reference test cases.
6.  Track energy, momentum, and angular momentum diagnostics.
7.  Export trajectories and metadata.
8.  Re-run an experiment from a saved configuration.
9.  Produce plots from saved data.
10. Explain numerical limitations.

### v0.5: Scientific framework

The intermediate release should add:

-   A documented model interface.
-   Multiple integration methods.
-   Structured experiment configuration.
-   Versioned output metadata.
-   Python bindings.
-   Automated verification reports.
-   Benchmark infrastructure.
-   Stable error handling.

### v1.0: Stable research tool

The first stable release should additionally have:

-   A supported public API.
-   A versioned experiment format.
-   Continuous integration on supported platforms.
-   A documented compatibility policy.
-   A reference validation suite.
-   Reproducible benchmark procedures.
-   A contributor process.
-   A clear list of validated and unvalidated capabilities.

A version number is not evidence of scientific validity. Each model and
intended use must have its own validation statement.

------------------------------------------------------------------------

# 3. Scientific integrity principles

## 3.1 The five layers of a computational result

GENESIS MUST distinguish five layers:

1.  **Physical or conceptual model:** the idealized representation of
    the system.
2.  **Mathematical model:** equations and conditions representing that
    conceptual model.
3.  **Numerical method:** the discrete algorithm used to approximate the
    mathematical solution.
4.  **Implementation:** the software and hardware execution of the
    algorithm.
5.  **Result:** computed data, including numerical and modeling
    limitations.

A failure in any layer can invalidate a conclusion.

A gravitational program may implement Newton's equations correctly but
still be unsuitable when relativistic effects matter. A physically
appropriate equation can also be implemented incorrectly or solved with
an unsuitable numerical method.

## 3.2 Verification

Verification asks: **Did we solve the mathematical model correctly?**

Examples:

-   Does the force implementation match the documented equation?
-   Does a numerical method achieve its expected convergence order?
-   Does a manufactured solution produce the expected error behavior?
-   Does a parallel implementation agree with a trusted reference within
    defined tolerances?
-   Does a conservation diagnostic behave as expected for the selected
    model and method?

Verification includes code verification and solution verification. These
are related but distinct.

## 3.3 Validation

Validation asks: **Is the mathematical model adequate for the intended
representation of the real system?**

Validation requires comparison with appropriate experimental
observations, trusted reference data, or established domain-specific
evidence. Agreement with another program is not automatically validation
if both programs share the same assumptions or errors.

Validation is always tied to an intended use and domain. A model
validated for one regime is not automatically validated for another.

## 3.4 Uncertainty quantification

Uncertainty quantification asks: **How do uncertainty in inputs,
parameters, models, and numerical approximations affect the result?**

Potential sources include:

-   Measurement uncertainty.
-   Initial-condition uncertainty.
-   Parameter uncertainty.
-   Model-form uncertainty.
-   Discretization error.
-   Solver tolerances.
-   Floating-point effects.
-   Approximation error.

GENESIS MUST NOT combine these into a single unexplained confidence
number.

## 3.5 Conservation laws are diagnostics, not universal proof

For an isolated Newtonian gravitational system, useful diagnostics
include total mass, linear momentum, angular momentum, and total energy.

For masses (m_i), positions (`\mathbf{x}`{=tex}\_i), and velocities
(`\mathbf{v}`{=tex}\_i):

\[ `\mathbf{P}`{=tex} = `\sum`{=tex}\_i m_i`\mathbf{v}`{=tex}\_i \]

\[ `\mathbf{L}`{=tex} = `\sum`{=tex}\_i `\mathbf{x}`{=tex}\_i
`\times `{=tex}m_i`\mathbf{v}`{=tex}\_i \]

For Newtonian point masses:

\[ T = `\frac{1}{2}`{=tex}`\sum`{=tex}\_i
m_i\|`\mathbf{v}`{=tex}\_i\|\^2 \]

\[ U =
-G`\sum`{=tex}\_{i\<j}`\frac{m_i m_j}{\|\mathbf{x}_j-\mathbf{x}_i\|}`{=tex}
\]

\[ E = T + U \]

These expressions assume the stated point-mass model and an isolated
system. External forces, collisions, softening, and other model choices
can change which quantities are conserved.

Conservation diagnostics can reveal implementation and integration
problems. They do not prove that a model represents nature adequately.

## 3.6 Dimensional analysis

GENESIS MUST treat units as part of the scientific meaning of
quantities.

A value such as `5.0` is not enough to describe a physical mass,
distance, or time unless the unit convention is explicit.

For Newtonian mechanics:

\[ \[F\] = \[M\]\[L\]\[T\]\^{-2} \]

\[ \[G\] = \[L\]^3\[M\]^{-1}\[T\]\^{-2} \]

The initial implementation may use normalized or dimensionless units,
but every experiment MUST state its unit convention.

## 3.7 Floating-point arithmetic

GENESIS MUST assume that ordinary floating-point arithmetic is
approximate.

The project must document:

-   Floating-point precision.
-   Accumulation order where relevant.
-   Tolerance policy.
-   NaN and infinity handling.
-   Overflow and underflow risks.
-   Determinism limitations.
-   Effects of compiler optimization and hardware.

Tests SHOULD use physically and numerically justified tolerances rather
than exact equality for computed floating-point values.

## 3.8 Scientific claims policy

A feature MUST NOT be described as discovering a new law, proving a
theory, or predicting a real-world phenomenon unless the claim has
appropriate scientific evidence and review.

A numerical pattern is an observation from a computation. It may be an
artifact of discretization, model assumptions, parameter selection,
boundary conditions, or implementation defects.

GENESIS should help users investigate such patterns, not prematurely
label them discoveries.

------------------------------------------------------------------------

# 4. Product scope and release boundaries

## 4.1 Initial supported problem

The first supported problem is a finite collection of point masses
interacting through Newtonian gravity in three-dimensional Euclidean
space, under explicitly stated assumptions.

The initial model assumes:

-   Bodies have positive finite masses.
-   Positions and velocities are finite three-dimensional vectors.
-   The gravitational constant is specified in a consistent unit system.
-   No external forces unless explicitly enabled.
-   No collision or merger model in the first minimal prototype.
-   No relativistic corrections.
-   No extended-body structure.
-   No automatic claim of physical realism for arbitrary initial
    conditions.

A numerical softening option may be introduced for specific research and
visualization use cases, but it changes the force law and MUST be
recorded as part of the model configuration. It MUST NOT be silently
enabled.

## 4.2 Initial user stories

-   As a user, I can define a small system of bodies with masses and
    initial states.
-   As a user, I can select a documented integrator.
-   As a user, I can execute a simulation for a specified interval.
-   As a user, I can inspect body trajectories.
-   As a user, I can inspect energy and momentum diagnostics.
-   As a user, I can save an experiment and reload it.
-   As a developer, I can add a test for a force law or solver.
-   As a researcher, I can identify the model assumptions and software
    version used to produce a dataset.

## 4.3 Deferred scientific domains

### Fluid dynamics

Deferred because a credible fluid solver requires decisions about
conservation form, discretization, fluxes, boundary conditions,
stability, shock treatment, and validation problems.

### Electromagnetism

Deferred because the platform must distinguish electrostatics,
magnetostatics, and time-dependent Maxwell systems, each with different
equations and numerical considerations.

### Quantum mechanics

Deferred because quantum models require complex-valued state
representations, operator semantics, normalization, boundary conditions,
and domain-specific numerical methods.

### General relativity

Deferred because it requires tensor mathematics, differential geometry,
coordinate choices, and much more specialized numerical infrastructure.

### Scientific machine learning

Deferred until the project has trusted numerical reference
implementations and well-defined datasets. A learned surrogate must be
compared against the underlying solver and must expose its training
domain and limitations.

------------------------------------------------------------------------

# 5. System architecture

## 5.1 Architectural overview

The platform is divided into logical layers:

1.  **User and experiment layer:** command-line tools and Python API.
2.  **Scientific model layer:** physical systems and governing
    equations.
3.  **Numerical layer:** integrators, solvers, and discretization
    methods.
4.  **Mathematical layer:** vectors, matrices, tensors, quantities, and
    units.
5.  **Execution layer:** CPU execution initially; accelerator backends
    later.
6.  **Data layer:** configuration, metadata, results, and provenance.
7.  **Visualization layer:** plotting and scientific inspection.

The layers are logical boundaries. They do not imply that every layer
must be a separate process or shared library.

## 5.2 Dependency direction

The dependency direction SHOULD point toward stable foundations.

-   Visualization may depend on result and metadata interfaces.
-   Experiment orchestration may depend on model, solver, and storage
    interfaces.
-   Physics models may depend on mathematical and numerical
    abstractions.
-   Numerical methods may depend on mathematical primitives and
    model-provided evaluations.
-   Low-level mathematical primitives MUST NOT depend on visualization
    or experiment UI code.

The core library MUST remain usable without the Python interface or
visualization packages.

## 5.3 Core architectural rule

A scientific model MUST NOT directly depend on a particular plotting
library or file browser.

A numerical solver MUST NOT require a particular graphical interface.

A storage adapter MUST NOT define the physical equations.

A compute backend MUST implement documented semantics for the operations
it supports. A backend is not allowed to silently change the
mathematical model.

## 5.4 Component responsibilities

### Math Core

Responsibilities:

-   Vector and matrix primitives where project-owned abstractions are
    justified.
-   Scalar and precision policies.
-   Geometry utilities.
-   Dimensional metadata support.
-   Numerical comparison utilities.

The initial project SHOULD use Eigen for general-purpose linear algebra
rather than immediately implementing a competing matrix package.

### Numerical Engine

Responsibilities:

-   ODE integration.
-   Force and right-hand-side evaluation interfaces.
-   Step control where appropriate.
-   Error estimation.
-   Solver diagnostics.
-   Convergence test utilities.

### Physics Modules

Responsibilities:

-   Model state.
-   Physical parameters.
-   Governing equations.
-   Force or derivative evaluation.
-   Model-specific diagnostics.
-   Model documentation and reference tests.

### Compute Engine

Responsibilities:

-   Execution policies.
-   Parallel loops where appropriate.
-   Memory ownership and data movement.
-   Backend capability reporting.
-   Backend-specific performance measurement.

### Data Engine

Responsibilities:

-   Experiment schema.
-   Metadata.
-   Serialization.
-   Checkpointing.
-   Dataset indexing.
-   Provenance.
-   Schema migration policy.

### Visualization

Responsibilities:

-   Plot trajectories and time series.
-   Inspect scalar and vector fields in future modules.
-   Display units and metadata.
-   Avoid modifying source result data.
-   Clearly label approximations and derived quantities.

### Experiment Engine

Responsibilities:

-   Load experiment configuration.
-   Validate parameters.
-   Instantiate a model and solver.
-   Run an experiment.
-   Collect diagnostics.
-   Write outputs and provenance.
-   Return structured errors.

## 5.5 Plugin architecture policy

GENESIS SHOULD begin with compile-time or statically linked modules. A
dynamic plugin ABI adds compatibility and security complexity and is not
necessary for the first release.

A future plugin system MUST define:

-   Versioned interfaces.
-   Ownership and lifetime rules.
-   Error propagation.
-   Capability discovery.
-   Dependency isolation.
-   Binary compatibility policy.
-   Trust and provenance rules.

Do not invent a plugin ABI before the core model and solver interfaces
have stabilized.

------------------------------------------------------------------------

# 6. Repository and module organization

## 6.1 Proposed repository layout

``` text
genesis-engine/
├── CMakeLists.txt
├── CMakePresets.json
├── LICENSE
├── NOTICE
├── README.md
├── GENESIS.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── CODE_OF_CONDUCT.md
├── SECURITY.md
├── CITATION.cff
│
├── cmake/
│   ├── Dependencies.cmake
│   ├── CompilerOptions.cmake
│   └── Sanitizers.cmake
│
├── include/
│   └── genesis/
│       ├── core/
│       ├── math/
│       ├── units/
│       ├── numerical/
│       ├── physics/
│       ├── compute/
│       ├── data/
│       └── experiment/
│
├── src/
│   ├── core/
│   ├── math/
│   ├── numerical/
│   ├── physics/
│   │   └── gravity/
│   ├── compute/
│   │   └── cpu/
│   ├── data/
│   └── experiment/
│
├── python/
│   ├── CMakeLists.txt
│   ├── bindings/
│   └── genesis/
│
├── apps/
│   └── genesis-cli/
│
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── numerical/
│   ├── regression/
│   └── data/
│
├── benchmarks/
│   ├── gravity/
│   └── methodology/
│
├── examples/
│   ├── gravity/
│   └── python/
│
├── docs/
│   ├── architecture/
│   ├── science/
│   ├── numerical-methods/
│   ├── user-guide/
│   ├── developer-guide/
│   └── decisions/
│
└── tools/
    ├── format/
    └── validation/
```

This is a target layout. The initial repository SHOULD contain only
directories that have a real purpose. Empty folders do not constitute
architecture.

## 6.2 Public headers

Public headers belong under `include/genesis/`.

Internal implementation headers SHOULD remain under `src/` unless there
is a clear reason to expose them.

Public headers MUST:

-   Include their direct dependencies.
-   Avoid relying on include order.
-   Avoid leaking unnecessary third-party implementation details.
-   Document ownership and lifetime.
-   Document exceptions or error return behavior.
-   Remain compatible with the declared public API policy.

## 6.3 Namespace policy

Use the `genesis` namespace. Avoid broad global namespace declarations
in headers.

Suggested nested namespaces:

-   `genesis::math`
-   `genesis::units`
-   `genesis::numerical`
-   `genesis::physics::gravity`
-   `genesis::compute`
-   `genesis::data`
-   `genesis::experiment`

Namespace structure may evolve, but public names should remain coherent
and documented.

------------------------------------------------------------------------

# 7. Mathematical foundation

## 7.1 Scope

The mathematical foundation should provide the operations required by
implemented scientific models without attempting to become a complete
symbolic mathematics system.

Initial requirements:

-   Three-dimensional vectors.
-   Basic matrix interoperability.
-   Dot and cross products.
-   Norms and normalization with zero checks.
-   Finite-value checks.
-   Scalar precision policy.
-   Tolerance helpers.
-   Unit-aware metadata at API boundaries.

## 7.2 Vector representation

The gravity module requires a three-component position, velocity,
acceleration, and force representation.

A vector should provide:

-   Three scalar components.
-   Addition and subtraction.
-   Scalar multiplication and division.
-   Dot product.
-   Cross product.
-   Squared norm and norm.
-   Finite-value validation.

The implementation may use Eigen's fixed-size vector types internally.
GENESIS SHOULD avoid creating a thin wrapper that merely duplicates
every Eigen function. A wrapper is justified only when it adds
project-specific semantics such as units, validation, serialization, or
stable public API behavior.

## 7.3 Precision policy

The initial scientific default SHOULD be IEEE 754 binary64 (`double`)
for state and accumulation unless a specific component documents another
choice.

Single precision MAY be explored for memory-sensitive or accelerator
workloads later, but it must have separate accuracy and validation
evidence.

Higher precision MAY be useful for reference calculations or selected
sensitive problems. It should not be added as a universal promise before
test cases demonstrate need.

## 7.4 Tolerance policy

GENESIS MUST distinguish:

-   Absolute tolerance.
-   Relative tolerance.
-   Scale-aware comparison.
-   Physical measurement uncertainty.
-   Solver error tolerance.
-   Regression-test tolerance.

A typical numerical comparison can be expressed as:

\[ \|a-b\| `\leq `{=tex}`\mathrm{atol}`{=tex} +
`\mathrm{rtol}`{=tex}\|b\| \]

This formula is a comparison policy, not a universal scientific accuracy
criterion. The values of `atol` and `rtol` must be justified for the
quantity and test.

Vector comparisons should specify whether the norm is Euclidean,
componentwise, or another explicitly chosen metric.

## 7.5 Matrix operations

The first gravity module may not need general matrix solvers. The
architecture should nevertheless allow future use of established linear
algebra libraries.

Do not implement custom matrix decompositions merely to increase the
project's apparent sophistication. Implement them only when there is a
measured need, a scientific requirement, or a pedagogical/reference
purpose with independent tests.

## 7.6 Random number generation

Randomized initial conditions and stochastic models require explicit
random-number generator selection and seed recording.

The API MUST make random seeds visible in experiment configuration.

The project MUST NOT promise bitwise-identical random streams across all
compiler, standard-library, and hardware combinations unless it owns and
tests the generator implementation and serialization contract.

------------------------------------------------------------------------

# 8. Physical units and quantity semantics

## 8.1 Requirements

Every experiment MUST declare a unit convention.

The first implementation may support:

1.  SI units.
2.  Explicitly documented normalized units.

Additional systems may be added later.

## 8.2 SI units

The SI system uses seven base units:

-   metre (m)
-   kilogram (kg)
-   second (s)
-   ampere (A)
-   kelvin (K)
-   mole (mol)
-   candela (cd)

The gravity module primarily needs mass, length, and time.

## 8.3 Normalized units

Normalized units can simplify equations and improve numerical
conditioning when chosen carefully. They do not eliminate dimensional
reasoning.

An experiment using normalized units MUST record:

-   Base reference mass.
-   Base reference length.
-   Base reference time.
-   Derived unit conventions.
-   Conversion rules to and from physical units, if known.

The user interface MUST NOT display normalized values with SI unit
labels.

## 8.4 Unit validation

The first release SHOULD validate unit consistency when experiment
configuration is loaded and when values cross public API boundaries.

The project MAY use a mature units library after evaluating its
licensing, API, compile-time cost, and integration behavior.

## 8.5 Unit metadata

Every stored physical quantity SHOULD include:

-   Quantity name.
-   Numeric representation.
-   Unit symbol or unit-system identifier.
-   Dimension or dimensional signature where available.
-   Optional description.
-   Provenance indicating whether the quantity was supplied, derived, or
    computed.

------------------------------------------------------------------------

# 9. Initial physics domain: Newtonian N-body dynamics

## 9.1 Model definition

The initial gravitational model represents (N) point masses in
three-dimensional Euclidean space interacting through Newtonian gravity.

For body (i), mass (m_i), and position (`\mathbf{x}`{=tex}\_i), the
acceleration is:

\[ `\mathbf{a}`{=tex}*i = G `\sum`{=tex}*{j `\ne `{=tex}i} m_j
`\frac{\mathbf{x}_j-\mathbf{x}_i}`{=tex}
{\|`\mathbf{x}`{=tex}\_j-`\mathbf{x}`{=tex}\_i\|\^3} \]

This expression assumes point masses and nonzero pairwise separation.
Collision handling and singular encounters require explicit policy.

The corresponding pair force magnitude is:

\[ F = G`\frac{m_i m_j}{r^2}`{=tex} \]

The vector force on body (i) due to body (j) is:

\[ `\mathbf{F}`{=tex}\_{ij} = Gm_im_j
`\frac{\mathbf{x}_j-\mathbf{x}_i}`{=tex}
{\|`\mathbf{x}`{=tex}\_j-`\mathbf{x}`{=tex}\_i\|\^3} \]

The acceleration expression follows by dividing the net force on body
(i) by (m_i).

## 9.2 State representation

The minimal state for (N) bodies consists of:

-   Mass array: (m_i).
-   Position array: (`\mathbf{x}`{=tex}\_i).
-   Velocity array: (`\mathbf{v}`{=tex}\_i).

The simulation state also includes:

-   Simulation time.
-   Step index.
-   Model parameters.
-   Unit convention.
-   Numerical method state, if required.
-   Diagnostics and status.

The implementation SHOULD consider a structure-of-arrays representation
for large particle counts, because it can improve memory access patterns
and vectorization. A small initial implementation may use an array of
body structures for clarity. The benchmark suite must determine when a
layout change is worthwhile.

## 9.3 Input validation

Before a simulation begins:

-   The body count must be nonzero.
-   Each mass must be finite and strictly positive for the initial
    point-mass model.
-   Positions and velocities must be finite.
-   The gravitational constant must be finite and positive.
-   The time step must be finite and positive for fixed-step
    integration.
-   The requested duration must be finite and nonnegative.
-   Unit metadata must be consistent.
-   Resource estimates must fit configured limits.

Invalid input MUST produce a clear error. It MUST NOT silently replace
invalid values with defaults.

## 9.4 Singular encounters and collisions

The point-mass Newtonian force is singular at zero separation.

The first prototype SHOULD detect coincident or numerically
indistinguishable positions and report a model-domain error rather than
generating NaN or infinity.

Possible later policies include:

-   Collision detection with event reporting.
-   Perfectly inelastic merging under a clearly defined model.
-   Elastic collision models where appropriate.
-   Regularization techniques for close encounters.
-   Gravitational softening for models where a softened potential is
    scientifically justified.

These choices are not interchangeable. They change the modeled system
and must be explicitly selected and documented.

## 9.5 Gravitational softening

A common softened acceleration form is:

\[ `\mathbf{a}`{=tex}*i = G `\sum`{=tex}*{j`\ne `{=tex}i} m_j
`\frac{\mathbf{x}_j-\mathbf{x}_i}`{=tex}
{(\|`\mathbf{x}`{=tex}\_j-`\mathbf{x}`{=tex}\_i\|^2+`\epsilon`{=tex}^2)\^{3/2}}
\]

Here (`\epsilon`{=tex}) is a softening length.

Softening modifies the force law at short distances. It can be
appropriate in some finite-resolution particle models, but it is not
simply a numerical fix that preserves the exact point-mass problem.

Requirements:

-   Softening MUST be disabled by default in the exact point-mass
    reference model.
-   A nonzero softening length MUST be recorded in experiment metadata.
-   The softened potential and corresponding energy diagnostic MUST be
    implemented consistently.
-   Documentation MUST explain the model change.
-   Tests MUST compare the softened implementation with its own
    documented equations.

## 9.6 Direct force calculation

The first force evaluator will use direct pairwise summation.

For each body (i), evaluate contributions from every body
(j`\ne `{=tex}i).

The total work scales quadratically with body count:

\[ W(N)=O(N\^2) \]

Advantages:

-   Simple to understand.
-   Straightforward to verify.
-   No spatial tree construction.
-   Useful as a reference implementation for approximate algorithms.

Disadvantages:

-   Becomes expensive as (N) grows.
-   Memory and compute demands rise quickly.
-   Parallel reductions can change floating-point summation order.

The direct solver MUST remain available as a reference even if faster
approximations are introduced.

## 9.7 Pair symmetry

A pairwise implementation can calculate each pair once and apply
equal-and-opposite forces to both bodies. This can preserve Newton's
third-law symmetry more directly than independently evaluating each
body's full force sum.

However, pair-once accumulation introduces parallel update and
synchronization challenges. The first implementation should prioritize
clarity and correctness. A pair-symmetric implementation may be
developed as a separately tested variant.

The project must measure momentum behavior rather than assume that a
particular summation strategy is superior in every execution mode.

## 9.8 Gravity module diagnostics

The initial diagnostics should include:

-   Total mass.
-   Total linear momentum.
-   Total angular momentum.
-   Kinetic energy.
-   Potential energy.
-   Total energy.
-   Minimum pairwise separation.
-   Maximum acceleration.
-   Simulation step count.
-   Wall-clock duration.
-   Force-evaluation count.

Each diagnostic MUST document its assumptions and units.

------------------------------------------------------------------------

# 10. Numerical methods and solver policy

## 10.1 Solver interface principles

A solver should advance a model without owning the scientific definition
of that model.

The model provides state and the required derivative or force
evaluations. The solver controls the numerical stepping procedure.

The interface must represent:

-   Current state.
-   Current simulation time.
-   Step size or step policy.
-   Model evaluation.
-   Solver status.
-   Diagnostics.
-   Error conditions.

Avoid designing an overly generic solver abstraction before the first
concrete use case exists. The first interface should support the gravity
module cleanly and be refactored only when a second real model exposes
missing abstractions.

## 10.2 Explicit Euler

Explicit Euler is:

\[ y\_{n+1}=y_n+h f(t_n,y_n) \]

It is first-order accurate and generally unsuitable for long-term
conservative orbital simulation because it does not preserve the
Hamiltonian structure.

It may be included as a pedagogical or comparison method, but MUST NOT
be the default orbital integrator.

## 10.3 Semi-implicit Euler

For a separable mechanical system, a symplectic Euler variant updates
velocity and then position:

\[
`\mathbf{v}`{=tex}\_{n+1}=`\mathbf{v}`{=tex}\_n+h`\mathbf{a}`{=tex}(`\mathbf{x}`{=tex}\_n)
\]

\[
`\mathbf{x}`{=tex}\_{n+1}=`\mathbf{x}`{=tex}*n+h`\mathbf{v}`{=tex}*{n+1}
\]

The precise variant and update ordering must be documented. It is first
order and can serve as a simple comparison method.

## 10.4 Störmer-Verlet / leapfrog

For a separable Hamiltonian with position-dependent forces, a common
velocity-Verlet form is:

\[ `\mathbf{x}`{=tex}\_{n+1}=
`\mathbf{x}`{=tex}\_n+h`\mathbf{v}`{=tex}\_n+
`\frac{h^2}{2}`{=tex}`\mathbf{a}`{=tex}(`\mathbf{x}`{=tex}\_n) \]

\[ `\mathbf{a}`{=tex}*{n+1}=`\mathbf{a}`{=tex}(`\mathbf{x}`{=tex}*{n+1})
\]

\[ `\mathbf{v}`{=tex}\_{n+1}= `\mathbf{v}`{=tex}\_n+ `\frac{h}{2}`{=tex}
\[`\mathbf{a}`{=tex}(`\mathbf{x}`{=tex}*n)+`\mathbf{a}`{=tex}(`\mathbf{x}`{=tex}*{n+1})\]
\]

For the applicable separable Hamiltonian setting, this method is second
order, time reversible, and symplectic.

It is a strong initial choice for fixed-step Newtonian gravitational
dynamics.

Important limitations:

-   It does not make every time step appropriate.
-   It does not remove phase error.
-   It does not guarantee a physically valid model.
-   Close encounters can require much smaller steps or specialized
    methods.
-   Naively changing the step size can destroy the symplectic property.
-   A softened force must be paired with a consistent potential when
    computing energy.

The project MUST state the exact variant implemented and test its
convergence behavior.

## 10.5 Adaptive Runge-Kutta methods

Adaptive Runge-Kutta methods estimate local error and adjust step size.
They are useful for many non-stiff ODE problems, but standard adaptive
Runge-Kutta methods are not symplectic.

They may be useful for:

-   Short-time high-accuracy trajectory calculations.
-   Non-Hamiltonian systems.
-   Models where local error control is more important than long-time
    geometric structure.

GENESIS should not present adaptive Runge-Kutta and symplectic
integration as interchangeable options. The user documentation must
explain their different strengths.

## 10.6 Solver selection policy

The solver-selection API SHOULD expose method properties, not just
names.

Useful metadata:

-   Method order.
-   Fixed-step or adaptive-step.
-   Explicit or implicit.
-   Symplectic status where mathematically applicable.
-   Error estimator availability.
-   Stiffness suitability.
-   Supported model traits.
-   Known limitations.

A method must not claim a property merely because it is commonly
associated with a family. The property must apply to the actual
implemented scheme and supported problem class.

## 10.7 Future numerical methods

Potential later methods include:

-   Higher-order symplectic compositions.
-   Adaptive methods designed for geometric integration.
-   Implicit Runge-Kutta methods.
-   Multistep methods.
-   Event detection.
-   Differential-algebraic equation solvers.
-   Partial differential equation discretizations.
-   Finite-volume methods.
-   Finite-element methods.
-   Spectral methods.

Each method requires its own specification, tests, and domain
suitability analysis.

------------------------------------------------------------------------

# 11. Numerical error and stability policy

## 11.1 Error categories

GENESIS documentation and diagnostics should distinguish:

-   Model-form error.
-   Input uncertainty.
-   Spatial discretization error.
-   Temporal discretization error.
-   Iterative solver error.
-   Approximation error.
-   Floating-point roundoff.
-   Implementation defects.
-   Data conversion or serialization error.

A single scalar error estimate cannot represent all these categories.

## 11.2 Convergence testing

For a method with expected order (p), a convergence test should compare
solutions at decreasing step sizes against an analytical solution or
sufficiently accurate reference.

For a suitable smooth problem, the global error should scale
approximately as:

\[ E(h)`\approx `{=tex}C h\^p \]

The observed order can be estimated using:

\[ p\_{`\mathrm{obs}`{=tex}} = `\frac{\log(E(h_1)/E(h_2))}`{=tex}
{`\log`{=tex}(h_1/h_2)} \]

when the two step sizes are in the asymptotic convergence regime and the
error measure is appropriate.

The test must not assume that every problem exhibits the theoretical
order at every step size.

## 11.3 Stability

Stability depends on the equation, method, step size, and problem
regime.

GENESIS MUST NOT infer stability from a simulation that merely completed
without crashing.

Where applicable, documentation should discuss:

-   Stability region.
-   Step-size restrictions.
-   Stiffness.
-   Long-time behavior.
-   Sensitivity to initial conditions.
-   Conditioning.
-   Boundary-condition effects.

## 11.4 Chaotic systems

Chaotic dynamics can amplify small differences in initial conditions and
numerical trajectories.

A long-term pointwise trajectory comparison may become meaningless even
when two implementations are consistent with the same model.

For chaotic systems, validation may require statistical, invariant,
distributional, or ensemble comparisons appropriate to the scientific
question.

The project must not label diverging long-time trajectories as an
implementation bug without analysis, nor dismiss all discrepancies as
chaos.

## 11.5 Error reporting

Diagnostics should report:

-   Quantity measured.
-   Reference quantity, if any.
-   Error definition.
-   Units.
-   Time or step index.
-   Tolerance.
-   Whether the threshold was exceeded.

Warnings should be distinct from fatal errors.

------------------------------------------------------------------------

# 12. Compute architecture

## 12.1 Initial CPU backend

The first backend is a portable CPU implementation.

Requirements:

-   Correct results on supported platforms.
-   Explicit precision.
-   No undefined behavior.
-   Controlled memory allocation.
-   Clear ownership.
-   Optional threading only after the serial reference path is tested.

## 12.2 Data layout

Two common layouts should be considered.

### Array of structures (AoS)

Each body stores mass, position, and velocity together.

Advantages:

-   Natural object representation.
-   Simple implementation.
-   Convenient for small systems.

Disadvantages:

-   May be less suitable for vectorized loops that access only one
    field.

### Structure of arrays (SoA)

Separate arrays store masses, positions, and velocities.

Advantages:

-   Contiguous access to individual fields.
-   Potentially better SIMD and accelerator behavior.
-   Convenient for bulk operations.

Disadvantages:

-   More complex ownership and indexing.
-   Less convenient for code organized around individual body objects.

The first implementation may use either. The choice must be benchmarked
using representative workloads, not guessed from style preference.

## 12.3 Parallel execution

Direct force evaluation offers parallel work across target bodies. Each
target's acceleration can be computed independently when reading a
stable position snapshot and writing to a distinct output slot.

Requirements:

-   State reads during a force evaluation must be consistent.
-   Parallel writes must not race.
-   Reductions must define their numerical behavior.
-   Thread count and backend must be recorded in provenance.
-   The serial implementation remains the reference path.

Parallel execution may change floating-point summation order.
Bitwise-identical output must not be promised unless explicitly
demonstrated.

## 12.4 GPU strategy

GPU support is deferred until:

1.  The CPU reference implementation is verified.
2.  Profiling identifies a meaningful bottleneck.
3.  Data layout and memory transfer costs are understood.
4.  A representative benchmark exists.
5.  Backend semantics are specified.

Kokkos is a candidate portability layer for future CPU and accelerator
execution. It is not a requirement for the initial prototype. Its
supported backends, compiler requirements, and C++ standard
compatibility must be checked against the exact version selected.

The project should avoid introducing CUDA, HIP, SYCL, and a portability
abstraction simultaneously.

## 12.5 Distributed computing

Distributed execution is deferred.

A future distributed backend will need to specify:

-   Partitioning.
-   Communication.
-   Synchronization.
-   Data ownership.
-   Fault behavior.
-   Reproducibility.
-   Checkpointing.
-   Load balancing.
-   Network and storage costs.

Distributed execution is not automatically faster. Communication and
synchronization may dominate computation.

------------------------------------------------------------------------

# 13. Data model and experiment format

## 13.1 Experiment as a first-class object

A GENESIS experiment is a versioned record containing:

-   Experiment identifier.
-   Model identifier and version.
-   Initial conditions.
-   Physical parameters.
-   Unit convention.
-   Solver identifier and configuration.
-   Execution backend.
-   Software build metadata.
-   Random seed information, where relevant.
-   Output selection.
-   Diagnostics configuration.
-   Start and end times.
-   Completion status.
-   Provenance.

## 13.2 Configuration format

The initial human-editable configuration MAY use TOML or YAML. The
project must choose one format and define a strict schema.

JSON MAY be used for interoperable metadata and machine interfaces.

Do not support several configuration formats in the first prototype
unless a real user need justifies the extra parser and testing burden.

## 13.3 Illustrative experiment configuration

The following is an illustrative configuration, not a promise that all
fields are implemented in v0.1.

``` toml
schema_version = "0.1"
experiment_name = "two_body_reference"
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
duration = 10.0

[output]
trajectory_interval = 10
diagnostics_interval = 1
format = "hdf5"

[execution]
backend = "cpu"
precision = "float64"
threads = 1
```

Initial body data may be stored in a separate table or dataset to avoid
making large configurations unwieldy.

## 13.4 Schema versioning

Every persisted experiment MUST declare a schema version.

Schema changes must be classified as:

-   Backward-compatible additions.
-   Deprecations.
-   Breaking changes.
-   Data migration requirements.

A reader MUST reject unsupported future schema versions with a useful
error rather than guessing.

## 13.5 HDF5

HDF5 is a candidate container for large scientific datasets. It supports
structured datasets and metadata, but it does not by itself define
GENESIS experiment semantics.

GENESIS must define:

-   Group and dataset names.
-   Numeric types.
-   Dimension ordering.
-   Units and attributes.
-   Schema version.
-   Compression policy.
-   Chunking policy.
-   Append and checkpoint semantics.
-   Error handling for incomplete files.

The first prototype may use a simpler output format for small
experiments if this reduces implementation complexity. HDF5 should be
introduced when structured trajectory storage becomes necessary.

## 13.6 Data integrity

The storage layer SHOULD support:

-   File integrity checks.
-   Explicit completion markers.
-   Temporary-file writing followed by safe finalization.
-   Detection of truncated or incomplete outputs.
-   Checksums for selected artifacts.
-   Metadata validation on read.

A file that exists is not necessarily a completed experiment.

------------------------------------------------------------------------

# 14. Reproducibility and provenance

## 14.1 Reproducibility levels

GENESIS should distinguish:

1.  **Configuration reproducibility:** the experiment settings can be
    reconstructed.
2.  **Computational reproducibility:** the same implementation and
    environment can be run again.
3.  **Numerical reproducibility:** outputs agree within documented
    numerical tolerances.
4.  **Bitwise reproducibility:** outputs are byte-for-byte identical.
5.  **Scientific reproducibility:** independent implementations or
    experiments support the same scientific conclusion within
    appropriate uncertainty.

The project must not use the word reproducible without making clear
which level is meant.

## 14.2 Provenance fields

Where available, record:

-   GENESIS version.
-   Git commit identifier.
-   Build type.
-   Compiler and version.
-   Compiler flags relevant to floating-point behavior.
-   Operating system.
-   CPU model.
-   GPU model and driver, if applicable.
-   Backend.
-   Thread count.
-   Precision.
-   Solver and parameters.
-   Model and parameters.
-   Input file hashes.
-   Random generator and seed.
-   Start and completion timestamps.
-   Output schema version.

Avoid collecting unnecessary personal or machine-identifying data.
Provenance should support scientific interpretation, not surveillance.

## 14.3 Checkpointing

Checkpointing is deferred until a long-running experiment justifies it.

A checkpoint must preserve enough state to resume correctly, including
solver-specific history where required. Saving only positions and
velocities may be insufficient for some multistep or adaptive methods.

Checkpoint compatibility must be versioned and tested.

------------------------------------------------------------------------

# 15. Visualization and user interfaces

## 15.1 Initial approach

The first visualization interface should be a Python plotting example
rather than a custom desktop application.

The goal is to inspect:

-   Position trajectories.
-   Time evolution.
-   Energy.
-   Momentum.
-   Angular momentum.
-   Minimum separation.
-   Solver diagnostics.

## 15.2 Visualization principles

Visualizations MUST:

-   Include units.
-   Identify the model and experiment.
-   State whether axes use physical or normalized units.
-   Distinguish raw data from interpolated or smoothed display data.
-   Avoid hiding missing or invalid values.
-   Provide access to the underlying numerical data.
-   Avoid implying scientific certainty through visual polish.

## 15.3 2D and 3D rendering

A future 3D viewer may use a mature scientific visualization framework
such as VTK or ParaView.

The project should not write a full rendering engine before the
scientific engine is useful.

## 15.4 User interface roadmap

-   v0.1: command line and Python plots.
-   v0.5: improved experiment inspection and reusable plotting
    utilities.
-   v1.x: optional interactive visualization integration.
-   Later: a dedicated desktop application only if the use cases justify
    it.

------------------------------------------------------------------------

# 16. Python interface

## 16.1 Purpose

Python is the user-facing experiment interface. C++ remains responsible
for performance-critical numerical kernels.

The Python layer should enable:

-   Creating models.
-   Setting initial conditions.
-   Selecting solvers.
-   Running experiments.
-   Loading outputs.
-   Plotting diagnostics.
-   Running parameter sweeps.
-   Comparing experiments.

## 16.2 Binding technology

pybind11 is a candidate for exposing C++ functionality to Python.

The selected pybind11 version must be checked for supported Python
versions, compiler requirements, packaging behavior, and licensing
before being pinned.

## 16.3 API sketch

Illustrative only:

``` python
import genesis

system = genesis.GravitySystem(
    gravitational_constant=1.0,
    units="normalized",
)

system.add_body(
    mass=1.0,
    position=(0.0, 0.0, 0.0),
    velocity=(0.0, 0.0, 0.0),
)

system.add_body(
    mass=0.001,
    position=(1.0, 0.0, 0.0),
    velocity=(0.0, 1.0, 0.0),
)

solver = genesis.VelocityVerlet(time_step=0.001)

result = genesis.run(
    system,
    solver=solver,
    duration=10.0,
)

result.plot_trajectories()
result.plot_energy()
result.save("two_body_reference.h5")
```

The exact API must be designed from implemented C++ interfaces, not
treated as fixed merely because this example is readable.

## 16.4 Python API requirements

-   Exceptions must communicate actionable errors.
-   Long-running calls should have cancellation or progress support when
    practical.
-   Large arrays should avoid unnecessary copies.
-   Array ownership and lifetime must be explicit.
-   Python objects must not retain dangling references to C++ state.
-   Documentation must distinguish copied data from views.
-   The package must identify supported Python versions.

------------------------------------------------------------------------

# 17. Public C++ API principles

## 17.1 API stability

The project should avoid promising ABI stability during early
development.

Before v1.0, source-level interfaces may change with clear release
notes.

After v1.0, public API changes should follow semantic versioning
principles where practical.

## 17.2 Error handling

The project must choose and document a consistent strategy.

Possible approaches:

-   Exceptions for construction, configuration, and unrecoverable API
    misuse.
-   Explicit status/result objects for expected runtime failures.
-   Structured diagnostic records for nonfatal numerical warnings.

Do not use exceptions as hidden control flow in performance-critical
inner loops.

## 17.3 Ownership

Every public API must document:

-   Who owns an object.
-   Whether a function copies or borrows data.
-   Lifetime requirements.
-   Thread-safety guarantees.
-   Whether an object may be mutated during execution.

## 17.4 Thread safety

Thread safety must be documented per class or function. The project must
not imply that all APIs are thread-safe merely because the compute
backend uses threads.

------------------------------------------------------------------------

# 18. Configuration and command-line interface

## 18.1 CLI purpose

The CLI should make experiments easy to run in scripts and automated
environments.

Proposed commands:

``` text
genesis --version
genesis validate experiment.toml
genesis run experiment.toml
genesis inspect result.h5
genesis export result.h5 --format csv
genesis benchmark gravity
```

Only commands that have been implemented and tested should appear in
release documentation.

## 18.2 Exit codes

The CLI should use documented exit codes for:

-   Success.
-   Invalid configuration.
-   Unsupported schema.
-   Numerical failure.
-   Storage failure.
-   Resource limit.
-   Internal error.

## 18.3 Logging

Logs should be structured enough for automated use.

Levels:

-   ERROR: operation failed.
-   WARN: operation continued with a relevant limitation.
-   INFO: important experiment lifecycle events.
-   DEBUG: developer diagnostics.
-   TRACE: highly detailed execution information, disabled by default.

Numerical diagnostics belong in experiment output, not only in transient
console logs.

------------------------------------------------------------------------

# 19. Testing strategy

## 19.1 Testing philosophy

Scientific software requires more than ordinary example-based unit
tests.

GENESIS should use several complementary forms of testing:

-   Unit tests.
-   Integration tests.
-   Numerical tests.
-   Regression tests.
-   Property-based tests where useful.
-   Performance benchmarks.
-   Cross-platform tests.
-   Data-format compatibility tests.

## 19.2 Unit tests

Test small deterministic functions:

-   Vector arithmetic.
-   Dot and cross products.
-   Norms.
-   Unit conversions.
-   Force from a two-body configuration.
-   Energy calculations.
-   Input validation.
-   Serialization primitives.

## 19.3 Numerical tests

Test mathematical properties:

-   Expected convergence order.
-   Symmetry behavior.
-   Conservation diagnostics.
-   Time reversibility where applicable.
-   Agreement with analytical solutions.
-   Behavior under step-size refinement.
-   Behavior near documented domain limits.

## 19.4 Integration tests

Run complete experiments and verify:

-   Configuration parsing.
-   Model construction.
-   Solver execution.
-   Output writing.
-   Output reading.
-   Provenance preservation.
-   Diagnostic generation.

## 19.5 Regression tests

Regression tests should preserve known cases and previously fixed
defects.

Expected values must have a documented origin. Do not copy outputs from
the current implementation and call them ground truth.

## 19.6 Property-based tests

Useful properties may include:

-   Translation invariance of internal Newtonian forces.
-   Rotation covariance of force vectors.
-   Scaling relationships under carefully defined transformations.
-   Equal-and-opposite pair force behavior for a pair-symmetric
    evaluator.
-   Finite output for valid, non-singular input.

Properties must be mathematically valid for the exact model and
numerical implementation.

## 19.7 Sanitizers and static analysis

The development process SHOULD use:

-   AddressSanitizer where supported.
-   UndefinedBehaviorSanitizer where supported.
-   ThreadSanitizer for relevant threaded code.
-   Compiler warnings.
-   Static analysis tools.
-   Formatting checks.

Tool availability differs by compiler and platform. CI should report
skipped checks clearly rather than implying they ran.

## 19.8 Test data policy

Test datasets must have documented provenance and compatible licenses.

Large scientific datasets should not be committed casually. Use small
deterministic fixtures for routine CI and separate documented workflows
for larger validation datasets.

------------------------------------------------------------------------

# 20. Verification, validation, and uncertainty quantification

## 20.1 Verification matrix for gravity

  -----------------------------------------------------------------------
  Test                    Purpose                 Evidence
  ----------------------- ----------------------- -----------------------
  Two-body force          Check equation and sign Analytical calculation

  Equal-and-opposite pair Check pair symmetry     Force comparison

  Circular orbit          Check orbital behavior  Known circular solution

  Kepler orbit            Check orbital elements  Analytical reference

  Step refinement         Check convergence       Error-order estimate

  Energy monitoring       Check long-time         Diagnostic history
                          behavior                

  Time reversal           Check reversible method Forward/backward
                                                  comparison

  Rotation transform      Check covariance        Transformed force
                                                  comparison

  Translation transform   Check internal-force    Shifted initial state
                          invariance              

  Serialization round     Check data integrity    Field-by-field
  trip                                            comparison
  -----------------------------------------------------------------------

## 20.2 Two-body circular orbit

For two point masses (m_1) and (m_2), separated by distance (r), the
relative circular orbital angular frequency under Newtonian gravity is:

\[ `\omega`{=tex}\^2 = `\frac{G(m_1+m_2)}{r^3}`{=tex} \]

The relative orbital speed is:

\[ v\_{`\mathrm{rel}`{=tex}} = `\sqrt{\frac{G(m_1+m_2)}{r}}`{=tex} \]

This provides a useful reference case when initial positions and
velocities are constructed consistently around the center of mass.

The test must account for numerical integration error and use a
documented tolerance. It must not demand an exactly closed numerical
orbit after an arbitrary number of steps.

## 20.3 Keplerian orbit

For an ideal two-body Newtonian system, relative motion follows a conic
section. For bound elliptical orbits, the eccentricity satisfies (0
`\le `{=tex}e \< 1).

A validation fixture should define:

-   Gravitational parameter.
-   Semi-major axis.
-   Eccentricity.
-   Initial anomaly.
-   Coordinate convention.
-   Unit convention.
-   Reference period.

The implementation should compare orbital elements and phase behavior
with appropriate tolerances.

## 20.4 Three-body tests

The general three-body problem does not have a universal simple
closed-form solution.

Use three-body tests for regression, qualitative behavior, and
comparison with high-accuracy reference integrations. Do not treat an
arbitrary attractive trajectory plot as a validation result.

Special configurations with known properties may be used when their
initial conditions and reference evidence are documented.

## 20.5 Validation statements

Each model should eventually publish a validation statement containing:

-   Intended use.
-   Physical regime.
-   Assumptions.
-   Reference evidence.
-   Metrics.
-   Acceptance thresholds.
-   Known limitations.
-   Date and software version.

Validation for one intended use does not automatically apply to all
possible uses.

------------------------------------------------------------------------

# 21. Benchmarking and performance engineering

## 21.1 Benchmark policy

Optimization should follow measurement.

Every performance claim must include:

-   Hardware and operating system.
-   Compiler and version.
-   Build type and flags.
-   Number of bodies.
-   Algorithm.
-   Precision.
-   Thread count.
-   Number of repetitions.
-   Warm-up policy.
-   Timing method.
-   Statistical summary.
-   Correctness comparison.

## 21.2 Initial benchmark cases

Suggested sizes:

-   2 bodies.
-   3 bodies.
-   10 bodies.
-   100 bodies.
-   1,000 bodies.
-   10,000 bodies, only if resource limits allow.

The initial direct solver scales quadratically. Large benchmarks must be
treated as optional and must not freeze a user's machine.

## 21.3 Benchmark metrics

Record:

-   Wall-clock time.
-   CPU time where available.
-   Force evaluations.
-   Interactions evaluated.
-   Memory use.
-   Time per integration step.
-   Bodies processed per second.
-   Error relative to a reference.
-   Diagnostic drift.

A faster result with unacceptable error is not a successful
optimization.

## 21.4 Optimization order

1.  Establish correctness.
2.  Establish a reproducible benchmark.
3.  Profile.
4.  Identify the dominant cost.
5.  Make one targeted change.
6.  Re-run correctness tests.
7.  Re-run performance tests.
8.  Document the result.

## 21.5 Barnes-Hut

Barnes-Hut is a candidate approximate force algorithm for larger N-body
systems.

It groups distant bodies using a hierarchical spatial tree and
approximates their combined influence using aggregate information such
as center of mass.

A common opening criterion compares a cell's size (s) with its distance
(d) from the target, using a threshold parameter (`\theta`{=tex}). Exact
definitions vary by implementation.

For typical distributions and suitable opening criteria, the method is
often described as having approximately (O(N`\log `{=tex}N)) work. This
is not a universal worst-case guarantee. Tree shape, particle
distribution, opening criterion, and implementation affect actual cost.

Requirements for a future implementation:

-   Preserve the direct solver as a reference.
-   Define the tree construction and opening criterion.
-   Record (`\theta`{=tex}) in experiment metadata.
-   Measure force error against direct summation.
-   Measure energy and momentum behavior.
-   Test clustered and nonuniform distributions.
-   Document approximation limits.

Barnes-Hut is not an exact substitute for direct summation. Its
approximation can affect conservation properties, and the project must
measure those effects.

## 21.6 Fast multipole methods

The fast multipole method (FMM) is a possible later research direction.
It uses hierarchical expansions and interactions between groups of
particles. Some formulations can achieve linear asymptotic complexity
for specified kernel and accuracy settings, but implementation
complexity and constants matter.

FMM should not be promised as a simple drop-in improvement. It requires
a separate design and validation effort.

------------------------------------------------------------------------

# 22. Build, packaging, and dependency policy

## 22.1 Language baseline

Proposed baseline: C++20.

The exact compiler versions and supported platforms must be declared in
CI and release notes. C++20 support varies by compiler version and
feature; selecting the language standard does not guarantee every
compiler implements every feature identically.

CMake should enforce the selected standard and required-standard
behavior rather than silently falling back to an older mode.

## 22.2 Build system

CMake is the proposed build system.

Requirements:

-   Explicit target dependencies.
-   No global include-path pollution where avoidable.
-   Separate library and test targets.
-   Reproducible dependency configuration.
-   Documented build presets.
-   Optional features controlled by explicit options.

## 22.3 Initial dependency candidates

  Dependency       Purpose                       Policy
  ---------------- ----------------------------- -----------------------------
  Eigen            Linear algebra                Candidate for initial use
  GoogleTest       C++ tests                     Candidate
  pybind11         Python bindings               Add when Python API begins
  HDF5             Structured scientific data    Add when needed
  VTK / ParaView   Scientific visualization      Optional later
  Kokkos           Portable parallel execution   Evaluate after CPU baseline

The table is a proposed stack, not a statement that every dependency is
installed or required.

## 22.4 Dependency selection checklist

Before adopting a dependency, evaluate:

-   License compatibility.
-   Maintenance activity.
-   Supported platforms.
-   Compiler requirements.
-   Versioning policy.
-   Security history.
-   API stability.
-   Build complexity.
-   Binary distribution implications.
-   Whether the project truly needs it.

Pin versions for reproducible builds. Update dependencies deliberately
and test the upgrade.

## 22.5 Licensing

Apache-2.0 is a proposed project license because it is permissive and
includes an express patent grant. Before publication, the project owner
should review the license text and ensure all bundled dependencies and
assets are compatible.

A `NOTICE` file should be used when required by dependencies or project
policy. Do not copy source code or datasets without checking their
licenses.

------------------------------------------------------------------------

# 23. Security, reliability, and resource limits

Scientific software is not exempt from ordinary software security.

## 23.1 Input safety

-   Validate file sizes before allocation.
-   Validate array dimensions and multiplication overflow.
-   Reject malformed configuration.
-   Avoid unbounded recursion on user-controlled data.
-   Avoid unsafe deserialization.
-   Treat imported datasets as untrusted input.
-   Do not execute code embedded in experiment files.

## 23.2 Resource limits

The CLI should support configurable limits for:

-   Maximum body count.
-   Maximum output size.
-   Maximum simulation steps.
-   Maximum wall-clock duration where practical.
-   Maximum memory budget where measurable.

Defaults should be conservative enough to avoid accidental resource
exhaustion on ordinary machines.

## 23.3 Failure handling

On failure, GENESIS should:

-   Report the failing operation.
-   Preserve useful diagnostic context.
-   Avoid corrupting a completed output file.
-   Mark incomplete experiments.
-   Release resources.
-   Return a documented error status.

## 23.4 Checkpoint integrity

Future checkpoint files must be treated as data, not executable content.
Their schema and compatibility must be validated before use.

------------------------------------------------------------------------

# 24. Documentation and scientific communication

## 24.1 Documentation layers

The project should maintain:

-   Founding architecture specification.
-   User installation guide.
-   Quick-start guide.
-   Scientific model documentation.
-   Numerical-method documentation.
-   API reference.
-   Developer build guide.
-   Testing and validation guide.
-   Benchmark methodology.
-   Release notes.
-   Architecture decision records.

## 24.2 Scientific model page template

Every model page should include:

1.  Model identifier.
2.  Intended use.
3.  Governing equations.
4.  Variable definitions.
5.  Units.
6.  Assumptions.
7.  Boundary and initial conditions.
8.  Numerical methods supported.
9.  Known failure modes.
10. Verification evidence.
11. Validation evidence.
12. References.
13. Example experiment.
14. Version and status.

## 24.3 Numerical method page template

Every numerical method page should include:

1.  Method name and variant.
2.  Mathematical problem class.
3.  Update equations.
4.  Order of accuracy.
5.  Stability considerations.
6.  Conservation or geometric properties, if applicable.
7.  Step-size behavior.
8.  Error estimator details, if any.
9.  Implementation precision.
10. Verification tests.
11. Known limitations.
12. References.

## 24.4 Avoiding false authority

The project must not use institutional names, logos, or scientific
language in a way that implies endorsement by CERN, NASA, a university,
or another organization.

GENESIS may cite their public work and compare methods fairly. It must
not imply partnership or validation without permission and evidence.

------------------------------------------------------------------------

# 25. Governance and contribution process

## 25.1 Early project governance

During the solo-development phase, the maintainer is responsible for:

-   Technical direction.
-   Release decisions.
-   Reviewing scientific claims.
-   Managing dependencies.
-   Maintaining the issue tracker.
-   Ensuring that tests and documentation match behavior.

As contributors join, review responsibilities should be shared according
to expertise.

## 25.2 Contribution categories

Contributions may include:

-   Documentation.
-   Tests.
-   Bug fixes.
-   Numerical methods.
-   Scientific models.
-   Performance improvements.
-   Data and visualization tools.
-   Build and packaging.
-   Scientific validation fixtures.

## 25.3 Scientific contributions

A contribution that adds a scientific model or numerical method should
include:

-   Mathematical description.
-   References.
-   Assumptions.
-   Tests.
-   Numerical behavior.
-   Known limitations.
-   Reproducible example.

A pull request that adds a new equation without tests and documentation
is incomplete.

## 25.4 Review checklist

Reviewers should ask:

-   Is the mathematical formulation correct?
-   Are variables and units defined?
-   Are assumptions explicit?
-   Does the implementation match the formulation?
-   Are edge cases addressed?
-   Are tests independent of the implementation under test?
-   Are numerical tolerances justified?
-   Are performance claims measured?
-   Is provenance preserved?
-   Does the change break public interfaces or file formats?

------------------------------------------------------------------------

# 26. Roadmap and milestones

Timelines are estimates, not commitments. A solo developer's available
time, prior experience, hardware, and the complexity of numerical
debugging can change them substantially.

## Phase 0: Project foundation

Deliverables:

-   Repository.
-   License and contribution policy.
-   CMake build.
-   C++20 compiler configuration.
-   Basic CI.
-   Unit-test target.
-   Formatting policy.
-   Minimal documentation.

Exit criteria:

-   Clean clone builds.
-   Tests run in CI.
-   Dependency versions are documented.

## Phase 1: Mathematical foundation

Deliverables:

-   Vector representation.
-   Finite-value checks.
-   Tolerance utilities.
-   Unit metadata.
-   Basic serialization primitives.
-   Unit tests.

Exit criteria:

-   Math tests pass.
-   Public types have documented ownership and semantics.
-   No unnecessary custom linear algebra package has been created.

## Phase 2: Gravity reference model

Deliverables:

-   Body state.
-   Gravity parameters.
-   Direct force evaluator.
-   Energy and momentum diagnostics.
-   Input validation.
-   Two-body reference cases.

Exit criteria:

-   Force results match independent analytical calculations.
-   Singular inputs fail clearly.
-   Diagnostics are tested.

## Phase 3: Numerical integration

Deliverables:

-   Fixed-step velocity-Verlet implementation.
-   Solver interface.
-   Time and step bookkeeping.
-   Orbital test fixtures.
-   Convergence tests.
-   Reversibility tests where applicable.

Exit criteria:

-   Observed convergence is consistent with the method's expected order
    in suitable tests.
-   Solver limitations are documented.
-   No unsupported universal accuracy claim is made.

## Phase 4: Experiment and data layer

Deliverables:

-   Configuration parser.
-   Schema version.
-   Experiment metadata.
-   Trajectory output.
-   Diagnostic output.
-   Save and reload workflow.

Exit criteria:

-   Experiment can be reconstructed from saved configuration.
-   Incomplete output is detectable.
-   Round-trip tests pass.

## Phase 5: Python interface

Deliverables:

-   C++ bindings.
-   Python package structure.
-   Experiment creation API.
-   Result loading.
-   Plotting examples.

Exit criteria:

-   Python can run a reference experiment.
-   Array ownership is documented.
-   Tests cover C++/Python boundaries.

## Phase 6: Performance baseline

Deliverables:

-   Benchmark harness.
-   Documented benchmark cases.
-   Profiling report.
-   Memory measurements.
-   Optional CPU parallel evaluator.

Exit criteria:

-   Performance claims are reproducible.
-   Optimizations retain numerical acceptance criteria.

## Phase 7: Approximate gravity

Deliverables:

-   Barnes-Hut tree.
-   Opening criterion.
-   Direct-force comparison.
-   Error and conservation analysis.
-   Distribution-sensitive benchmarks.

Exit criteria:

-   Approximation error is measured.
-   Performance crossover is documented.
-   Direct solver remains available.

## Phase 8: Stable framework

Deliverables:

-   Public API review.
-   Schema compatibility policy.
-   Full documentation.
-   Validation report.
-   Release process.
-   Contributor workflow.

Exit criteria:

-   v1.0 scope is explicitly bounded.
-   Each supported model has a validation statement.
-   Known limitations are published.

------------------------------------------------------------------------

# 27. Initial prototype acceptance criteria

The first usable prototype is **GENESIS Gravity Lab v0.1**.

## 27.1 Functional requirements

-   FR-001: The program MUST accept a finite set of positive-mass
    bodies.
-   FR-002: The program MUST accept three-dimensional positions and
    velocities.
-   FR-003: The program MUST calculate Newtonian gravitational
    acceleration.
-   FR-004: The program MUST support a documented fixed time step.
-   FR-005: The program MUST implement a documented integration method.
-   FR-006: The program MUST record simulation time and step count.
-   FR-007: The program MUST calculate total energy for the stated
    model.
-   FR-008: The program MUST calculate total linear momentum.
-   FR-009: The program MUST calculate total angular momentum.
-   FR-010: The program MUST export trajectory data.
-   FR-011: The program MUST preserve experiment configuration.
-   FR-012: The program MUST report invalid and singular input clearly.

## 27.2 Scientific requirements

-   SR-001: The force law MUST be documented.
-   SR-002: The units MUST be explicit.
-   SR-003: The integrator's order and applicable problem class MUST be
    documented.
-   SR-004: A two-body reference test MUST exist.
-   SR-005: A step-refinement test MUST exist.
-   SR-006: Energy diagnostics MUST state their assumptions.
-   SR-007: No claim of physical validation may be made without
    validation evidence.

## 27.3 Engineering requirements

-   ER-001: A clean build MUST be documented.
-   ER-002: Unit tests MUST run automatically.
-   ER-003: The project MUST compile with the declared supported
    toolchain.
-   ER-004: Compiler warnings SHOULD be enabled.
-   ER-005: The code MUST avoid undefined behavior.
-   ER-006: Public interfaces MUST document ownership.
-   ER-007: The program MUST not allocate unbounded memory from
    unchecked input.
-   ER-008: Build and run instructions MUST be reproducible.

## 27.4 Prototype definition of done

The prototype is done only when a user other than the author can:

1.  Clone the repository.
2.  Build it using the documented instructions.
3.  Run a supplied experiment.
4.  Inspect the output.
5.  Re-run the experiment.
6.  Compare diagnostics.
7.  Understand the model assumptions and numerical limitations.

------------------------------------------------------------------------

# 28. Risks and mitigations

## R-001: Scope explosion

**Risk:** Attempting to implement every branch of physics before one
module is reliable.

**Mitigation:** Keep v0.1 restricted to Newtonian N-body dynamics. Add
domains only after the shared interfaces have been proven by a second
real use case.

## R-002: Incorrect numerical assumptions

**Risk:** A method is used outside its suitable problem class.

**Mitigation:** Document method properties, create reference tests, and
require review of numerical claims.

## R-003: Attractive but misleading visualization

**Risk:** Visual quality creates unjustified confidence.

**Mitigation:** Show units, diagnostics, model settings, and limitations
alongside plots.

## R-004: Premature GPU work

**Risk:** Backend complexity consumes development time before a correct
reference exists.

**Mitigation:** Establish CPU correctness and profile first.

## R-005: Overengineering abstractions

**Risk:** Generic frameworks are created without a second real model to
validate them.

**Mitigation:** Start with a small concrete interface. Generalize only
when actual requirements justify it.

## R-006: Dependency sprawl

**Risk:** Too many libraries create build and compatibility problems.

**Mitigation:** Adopt dependencies only when they solve a demonstrated
need.

## R-007: Unreproducible benchmarks

**Risk:** Performance claims cannot be repeated.

**Mitigation:** Record hardware, compiler, flags, problem size,
precision, and benchmark procedure.

## R-008: Incomplete scientific validation

**Risk:** A verified implementation is mistakenly described as a
validated physical model.

**Mitigation:** Separate verification and validation in documentation
and release notes.

## R-009: Solo-maintainer burnout

**Risk:** The project becomes too large to maintain.

**Mitigation:** Keep milestones small, automate tests, write
documentation alongside code, and prefer a small dependable core over a
large unfinished platform.

## R-010: Incompatible data formats

**Risk:** Early experiment files become impossible to read after schema
changes.

**Mitigation:** Version schemas from the beginning and maintain
migration tests.

## R-011: Hardware constraints

**Risk:** The development machine cannot run large simulations or
expensive validation workloads.

**Mitigation:** Keep small deterministic CI fixtures, estimate memory
before allocation, and make large benchmarks optional. A useful
scientific engine does not require a massive simulation to validate its
basic algorithms.

------------------------------------------------------------------------

# 29. Research directions

This section describes possible future work. None of these items should
be advertised as implemented until evidence exists.

## 29.1 GPU-accelerated computing

Potential work:

-   Portable parallel kernels.
-   Device memory management.
-   Kernel fusion where appropriate.
-   Mixed-precision experiments.
-   CPU/GPU result comparisons.
-   Performance portability studies.

Research questions:

-   Which workloads are compute-bound?
-   Which are memory-bound?
-   What is the transfer overhead?
-   What accuracy is lost under reduced precision?
-   How does parallel reduction order affect reproducibility?

## 29.2 Physics-informed machine learning

Potential work:

-   Learned surrogate models.
-   Physics-informed neural networks.
-   Differentiable simulation components.
-   Parameter estimation.
-   Reduced-order modeling.

Requirements:

-   Training data provenance.
-   Model architecture and parameter records.
-   Training and validation splits.
-   Baseline numerical solver comparison.
-   Out-of-distribution warning policy.
-   Uncertainty and error analysis.

A neural network that fits a training dataset is not automatically a
scientifically valid simulator.

## 29.3 Automated experiment exploration

Potential work:

-   Parameter sweeps.
-   Sensitivity analysis.
-   Design-of-experiments tools.
-   Automated detection of unusual numerical behavior.
-   Candidate relationship fitting.
-   Reproducible experiment generation.

Any automated candidate discovery must be treated as hypothesis
generation. Human review and independent testing are required before a
candidate relationship is presented as a scientific result.

## 29.4 Multiphysics coupling

Potential work:

-   Shared state and field interfaces.
-   Coupled differential equations.
-   Exchange of boundary conditions.
-   Multirate integration.
-   Conservation-aware coupling.

Multiphysics coupling is difficult because individually reasonable
solvers can produce an inaccurate coupled system. It should be
introduced only with a clearly defined use case and validation problem.

## 29.5 Distributed computing

Potential work:

-   Domain decomposition.
-   Distributed particle data.
-   Communication-aware algorithms.
-   Checkpointing.
-   Fault recovery.
-   Work scheduling.

The project should first establish a single-machine performance and
correctness baseline.

## 29.6 Scientific discovery workflows

Long-term research ambition:

Create workflows that allow researchers to formulate a model, define a
parameter space, execute reproducible experiments, compare outputs,
identify anomalies, and generate candidate explanations for human
evaluation.

This is a workflow ambition, not a promise that software can
autonomously discover new physical laws.

------------------------------------------------------------------------

# 30. Glossary

**Accuracy:** Closeness of a computed or measured value to an
appropriate reference.

**Backend:** An implementation that executes operations on a particular
hardware or software environment.

**Boundary condition:** A mathematical condition imposed at the boundary
of a modeled domain.

**Convergence:** Behavior in which a numerical approximation approaches
a target solution as a discretization parameter is refined.

**Determinism:** The property that a computation produces the same
result under specified conditions. Determinism may depend on execution
order, hardware, compiler, and parallel reductions.

**Discretization:** Replacing a continuous mathematical problem with a
finite computational representation.

**Experiment:** A versioned configuration, execution, and result record.

**Hamiltonian system:** A dynamical system described by Hamilton's
equations and a Hamiltonian function.

**Integrator:** A numerical method for advancing a differential equation
in time.

**Model-form error:** Error caused by the mathematical model's
representation of the real system.

**Numerical stability:** A property describing how numerical errors
behave under a method and problem.

**Provenance:** Information recording how data or results were produced.

**Reproducibility:** The ability to reconstruct or repeat an experiment
at a clearly stated level.

**Solver:** An algorithm used to compute an approximate solution to a
mathematical problem.

**Symplectic method:** A numerical method that preserves the symplectic
structure for applicable Hamiltonian problems.

**Uncertainty quantification:** The study and characterization of
uncertainty in model inputs, parameters, numerical calculations, and
outputs.

**Validation:** Evidence that a model is adequate for a specified
intended use.

**Verification:** Evidence that the implementation and numerical
calculation correctly solve the specified mathematical model.

------------------------------------------------------------------------

# 31. References and technical resources

The following are starting references for implementation and review.
They are not endorsements of GENESIS and do not imply that GENESIS has
been validated by the referenced organizations.

## 31.1 Numerical integration and Hamiltonian systems

1.  Haruo Yoshida, *Symplectic Integrators for Hamiltonian Systems:
    Basic Theory*.\
    https://www.cambridge.org/core/services/aop-cambridge-core/content/view/A43D2E2B93A4A4FC8764AC276403C1D1/S0074180900091440a.pdf/symplectic-integrators-for-hamiltonian-systems-basic-theory.pdf

2.  J. M. Sanz-Serna, *Symplectic Integrators for Hamiltonian Problems:
    An Overview*.\
    https://www.cambridge.org/core/journals/acta-numerica/article/abs/symplectic-integrators-for-hamiltonian-problems-an-overview/D835AE296BE8F4C76A42888E61E68E90

These references support the importance of geometric structure in
numerical integration of Hamiltonian systems. GENESIS must still verify
the properties of its exact implemented method.

## 31.2 N-body algorithms

3.  J. Barnes and P. Hut, *A hierarchical O(N log N) force-calculation
    algorithm*, Nature 324, 446--449 (1986).\
    https://doi.org/10.1038/324446a0

4.  University of Washington, *The Barnes-Hut Approximation: Efficient
    computation of N-body forces*.\
    https://idl.uw.edu/living-papers-paper/barnes-hut/

5.  University of Texas, *Barnes-Hut algorithm overview*.\
    https://iss.oden.utexas.edu/?p=projects/galois/scientific/barnes_hut

Barnes-Hut is an approximation. Its complexity and error depend on the
problem and implementation. The direct algorithm should remain a
reference.

## 31.3 Scientific verification and validation

6.  ASME, *Verification, Validation, and Uncertainty Quantification*.\
    https://www.asme.org/codes-standards/publications-information/verification-validation-uncertainty

7.  NASA Technical Reports Server, resources on verification,
    validation, and uncertainty quantification.\
    https://ntrs.nasa.gov/

The intended-use principle is important: validation for one use does not
automatically extend to another.

## 31.4 C++ and build tools

8.  CMake documentation, `CXX_STANDARD`.\
    https://cmake.org/cmake/help/latest/prop_tgt/CXX_STANDARD.html

9.  ISO C++ information.\
    https://isocpp.org/

10. Eigen documentation.\
    https://eigen.tuxfamily.org/

The exact compiler, CMake, and Eigen versions must be pinned and tested
by the project.

## 31.5 Python bindings

11. pybind11 documentation.\
    https://pybind11.readthedocs.io/

## 31.6 Parallel computing

12. Kokkos documentation.\
    https://kokkos.org/kokkos-core-wiki/

Kokkos is a candidate for future portability. The selected release's
compiler, C++ standard, and backend support must be checked before
adoption.

## 31.7 Scientific data

13. The HDF Group, HDF5 documentation.\
    https://www.hdfgroup.org/solutions/hdf5/

HDF5 supplies a data format and library. GENESIS must define its own
schema and metadata conventions.

## 31.8 Scientific visualization

14. VTK documentation.\
    https://vtk.org/

15. ParaView documentation.\
    https://www.paraview.org/

## 31.9 Project governance and packaging

16. Apache License 2.0.\
    https://www.apache.org/licenses/LICENSE-2.0

17. Semantic Versioning.\
    https://semver.org/

18. GitHub Actions documentation.\
    https://docs.github.com/actions

------------------------------------------------------------------------

# 32. Architecture decision records

Architecture decisions should be recorded in `docs/decisions/`. The
following are initial proposals.

## ADR-001: C++20 for the core

**Status:** Proposed.

**Context:** The project needs a compiled language with control over
memory layout, numerical kernels, and interoperability with scientific
libraries.

**Decision:** Use C++20 as the initial core baseline.

**Consequences:**

-   Requires a documented compiler support matrix.
-   Requires CI coverage.
-   Does not imply every C++20 feature should be used.
-   Python bindings remain a separate layer.

## ADR-002: Python as the experiment interface

**Status:** Proposed.

**Context:** Python has a mature scientific ecosystem and is suitable
for experiment orchestration and analysis.

**Decision:** Provide Python bindings to the C++ core.

**Consequences:**

-   C++ remains the reference implementation for numerical kernels.
-   Binding ownership and array-copy behavior must be documented.
-   Python package compatibility must be tested.

## ADR-003: Direct N-body force evaluation as the reference algorithm

**Status:** Proposed.

**Context:** The direct method is simple and independently testable.

**Decision:** Implement direct pairwise gravity first and preserve it as
a reference when approximate methods are introduced.

**Consequences:**

-   Initial large-N performance is limited.
-   The method provides a baseline for force-error measurements.
-   Optimized algorithms can be compared against it.

## ADR-004: Fixed-step velocity-Verlet as the initial orbital integrator

**Status:** Proposed.

**Context:** The first domain is a separable Newtonian mechanical system
with position-dependent conservative forces.

**Decision:** Implement a documented velocity-Verlet variant as the
initial production integrator for the gravity prototype.

**Consequences:**

-   Step size is explicit.
-   Close encounters may require smaller steps or another method.
-   The project must test convergence and long-time diagnostics.
-   Adaptive integration is a separate future capability.

## ADR-005: Defer GPU support

**Status:** Proposed.

**Context:** Accelerator development adds complexity before correctness
and bottlenecks are known.

**Decision:** Complete and benchmark a CPU reference first.

**Consequences:**

-   Initial performance is limited by CPU execution.
-   Future GPU work can use measured bottlenecks and established tests.

## ADR-006: Version experiment schemas from the beginning

**Status:** Proposed.

**Context:** Scientific outputs must remain interpretable across
software releases.

**Decision:** Every persisted experiment declares a schema version.

**Consequences:**

-   Readers can reject unsupported formats safely.
-   Migrations require explicit tests.
-   Schema evolution becomes a maintained project responsibility.

------------------------------------------------------------------------

# 33. Appendices

## Appendix A: Initial equation reference

### A.1 Newton's law of gravitation

\[ F=G`\frac{m_1m_2}{r^2}`{=tex} \]

### A.2 Vector acceleration

\[ `\mathbf{a}`{=tex}*i = G`\sum`{=tex}*{j`\ne `{=tex}i}
m_j`\frac{\mathbf{x}_j-\mathbf{x}_i}`{=tex}
{\|`\mathbf{x}`{=tex}\_j-`\mathbf{x}`{=tex}\_i\|\^3} \]

### A.3 Kinetic energy

\[ T=`\frac{1}{2}`{=tex}`\sum`{=tex}\_i m_i\|`\mathbf{v}`{=tex}\_i\|\^2
\]

### A.4 Potential energy

\[ U=-G`\sum`{=tex}\_{i\<j}`\frac{m_im_j}{r_{ij}}`{=tex} \]

### A.5 Total energy

\[ E=T+U \]

### A.6 Linear momentum

\[ `\mathbf{P}`{=tex}=`\sum`{=tex}\_i m_i`\mathbf{v}`{=tex}\_i \]

### A.7 Angular momentum

\[
`\mathbf{L}`{=tex}=`\sum`{=tex}\_i`\mathbf{x}`{=tex}\_i`\times `{=tex}m_i`\mathbf{v}`{=tex}\_i
\]

These equations apply to the stated Newtonian point-mass model. A
modified force law requires corresponding changes to potential energy
and diagnostics.

## Appendix B: Initial test matrix

  -----------------------------------------------------------------------
  Area                    Minimum test            Expected evidence
  ----------------------- ----------------------- -----------------------
  Vector math             Addition, dot, cross,   Analytic values
                          norm                    

  Input validation        NaN, infinity, invalid  Clear rejection
                          mass                    

  Gravity                 Two-body acceleration   Analytic calculation

  Symmetry                Pair force              Equal and opposite

  Integrator              Step refinement         Expected order

  Orbit                   Circular two-body case  Reference period and
                                                  orbit

  Diagnostics             Energy and momentum     Correct formula

  Transformations         Translation and         Invariant/covariant
                          rotation                behavior

  Storage                 Save and reload         Round-trip equality
                                                  within format rules

  Provenance              Reload metadata         Required fields present

  CLI                     Invalid config          Nonzero documented exit
                                                  code

  Python                  Run reference           Result agrees with C++
                          experiment              reference
  -----------------------------------------------------------------------

## Appendix C: Experiment metadata checklist

-   [ ] Schema version.
-   [ ] Experiment identifier.
-   [ ] Model identifier.
-   [ ] Model version.
-   [ ] Governing parameter values.
-   [ ] Initial conditions.
-   [ ] Unit system.
-   [ ] Solver identifier.
-   [ ] Solver configuration.
-   [ ] Precision.
-   [ ] Backend.
-   [ ] Thread count.
-   [ ] Software version.
-   [ ] Build identifier.
-   [ ] Input hashes where appropriate.
-   [ ] Random generator and seed, if applicable.
-   [ ] Start and end time.
-   [ ] Completion status.
-   [ ] Output dataset descriptions.
-   [ ] Diagnostics definitions.

## Appendix D: Pull request checklist

-   [ ] The change has a clear purpose.
-   [ ] The scientific or engineering basis is documented.
-   [ ] Public interfaces are reviewed.
-   [ ] Tests are added or updated.
-   [ ] Numerical tolerances are justified.
-   [ ] No unverified scientific claim is introduced.
-   [ ] Documentation matches behavior.
-   [ ] Dependencies and licenses are reviewed.
-   [ ] Performance claims include benchmark evidence.
-   [ ] Data schema changes are versioned.
-   [ ] Failure paths are tested.

## Appendix E: Release checklist

-   [ ] Clean build from a fresh checkout.
-   [ ] Supported-platform CI passes.
-   [ ] Unit tests pass.
-   [ ] Integration tests pass.
-   [ ] Numerical verification suite passes.
-   [ ] Known validation limits are documented.
-   [ ] Dependency versions are recorded.
-   [ ] Changelog is updated.
-   [ ] API changes are documented.
-   [ ] Data schema compatibility is checked.
-   [ ] Release artifacts are reproducible where practical.
-   [ ] No claim exceeds the available evidence.

## Appendix F: First implementation sequence

The first implementation should proceed in this order:

1.  Create repository and license.
2.  Add CMake project.
3.  Add one library target.
4.  Add one test target.
5.  Add a minimal vector/state representation.
6.  Add input validation.
7.  Add direct gravitational acceleration.
8.  Test the two-body force calculation.
9.  Add velocity-Verlet.
10. Test step refinement.
11. Add energy and momentum diagnostics.
12. Add a small CLI experiment.
13. Write trajectory output.
14. Add Python plotting.
15. Document the limitations.

Do not create empty abstractions for future GPU, distributed, quantum,
fluid, or machine-learning modules during this sequence.

## Appendix G: Definition of scientific readiness

A GENESIS model is not ready for a scientific-use claim merely because
it compiles or produces plausible plots.

At minimum, the project should be able to answer:

1.  What equations are solved?
2.  What assumptions are made?
3.  What numerical method is used?
4.  What is the method's expected accuracy?
5.  What tests verify the implementation?
6.  What evidence validates the model for its intended use?
7.  What uncertainty sources are known?
8.  What parameter and resolution limits apply?
9.  Can the experiment be reconstructed?
10. Are the results and limitations independently inspectable?

If these questions cannot be answered, the feature should be labeled
experimental.

------------------------------------------------------------------------

# Final founding statement

GENESIS will be built by earning complexity rather than declaring it.

The first milestone is not a universal universe simulator, an autonomous
scientific intelligence, or a GPU cluster. It is a small, correct,
documented, reproducible scientific computation.

Every future capability must build on that foundation.

The project's ambition is large. Its first implementation must be
narrow. Its scientific claims must remain proportional to its evidence.

**Build the reference. Verify the mathematics. Measure the error.
Preserve the experiment. Then expand.**
