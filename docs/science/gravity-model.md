# Newtonian N body gravity model

**Model identifier:** `gravity.newtonian_nbody`
**Model version:** 0.1
**Status:** Implemented in GENESIS 0.1.0

## 1. Intended use

The model represents a finite collection of point masses interacting
through Newtonian gravity in three dimensional Euclidean space. It is
intended for systems of up to a few thousand bodies, where the direct
pairwise evaluation of at most a few million interactions per step is
affordable. It is also intended for dynamics dominated by Newtonian
gravity: reference orbits, classroom demonstrations, and verification
experiments. It is not intended for close encounter studies, collision
modeling, relativistic regimes, or systems beyond the configured body limit
where approximate force algorithms are required.

## 2. Governing equations

For body `i` with mass `m_i` and position `x_i`, the acceleration is:

    a_i = G * sum over j != i of m_j * (x_j - x_i) / |x_j - x_i|^3

The pair force magnitude between bodies `i` and `j` at separation `r` is:

    F = G * m_i * m_j / r^2

With the softening length `eps` the acceleration uses the regularized
denominator:

    a_i = G * sum over j != i of m_j * (x_j - x_i) / (|x_j - x_i|^2 + eps^2)^(3/2)

## 3. Variable definitions

| Symbol | Meaning | Unit |
|---|---|---|
| `m_i` | Mass of body i. | mass |
| `x_i` | Position of body i. | length |
| `v_i` | Velocity of body i. | length per time |
| `G` | Gravitational constant. | length^3 mass^-1 time^-2 |
| `eps` | Softening length. | length |
| `r_ij` | Distance between bodies i and j. | length |

Positions and velocities are three component vectors in Euclidean space.

## 4. Units

The experiment declares its unit convention: `si` or `normalized`. SI is
the International System of Units; in SI the base units of the model are
the metre, the kilogram, and the second. Normalized units record the
reference mass, length, and time that define the conversion to SI; one
normalized mass equals the recorded mass scale in kilograms, and
correspondingly for length and time. Normalized values are displayed with
normalized labels, never with SI labels. The declared convention is carried
into every output record.

## 5. Assumptions

1. Bodies are point masses with positive finite mass.
2. Positions and velocities are finite.
3. The system is isolated: no external forces act on any body.
4. The gravitational constant is finite and positive.
5. No collisions or mergers occur; bodies that coincide are a model
   domain error in the exact model.
6. No relativistic corrections are applied.
7. With the exact model, every pair separation is nonzero.

## 6. Boundary and initial conditions

Initial conditions are the masses, positions, and velocities of all bodies.
The time origin is zero. A run advances the system for the planned number
of fixed steps. The executed end time is the step count times the step
size, which may differ from the requested duration by less than one step.

## 7. Numerical methods supported

| Method | Order | Role |
|---|---|---|
| Velocity Verlet | 2 | Default integrator. |
| Semi implicit Euler | 1 | Comparison method. |
| Explicit Euler | 1 | Comparison method. |

The methods are documented in
[../numerical-methods/](../numerical-methods/). Explicit Euler is not a
default orbital integrator because its energy drifts systematically.

## 8. Known failure modes

1. Two bodies that occupy the same point stop the exact model with a
   model domain error rather than a division producing infinity.
2. A step that produces non finite state stops the run with a numerical
   failure status.
3. Close encounters require much smaller steps than the rest of the orbit;
   the fixed step methods of this version cannot adapt.
4. Chaotic systems amplify small differences; long term pointwise
   comparisons of trajectories are not meaningful for them.
5. Integration error accumulates as phase drift; energy diagnostics staying
   bounded does not imply the trajectory is accurate.

## 9. Verification evidence

The verification suite in `tests/` covers:

1. Two body acceleration against an analytic value.
2. Equal and opposite pair forces and zero net internal force.
3. Translation invariance and rotation covariance of the force field.
4. Circular orbit closure over one period.
5. Kepler orbit periapsis return over one period.
6. Step refinement convergence to the expected method order.
7. Time reversal of the default integrator.
8. Energy diagnostics against analytic values.
9. Softened force and consistent softened potential against their
   documented equations.
10. Configuration, serialization, and command line behavior.

## 10. Validation evidence

None. This version has no comparison against observational data or
independent reference solutions beyond the analytic cases named in
verification. No claim of physical validation is made for any use.

## 11. References

1. A. Chenciner and R. Montgomery, "A remarkable periodic solution of the
   three body problem in the case of equal masses", Annals of Mathematics
   152, 881 to 901 (2000). Source of the figure eight example.
   https://annals.math.princeton.edu/articles/12364
2. GENESIS.md, sections 3 and 9, for the integrity principles and the model
   specification this page implements.

## 12. Example experiment

See `examples/gravity/two_body.toml`. The example declares normalized
units, the exact point mass model, and the default integrator.

## 13. Version and status

Model version 0.1, implemented in GENESIS 0.1.0. Changes to the equations,
assumptions, or diagnostics of this page require a changelog entry and a
version increment.
