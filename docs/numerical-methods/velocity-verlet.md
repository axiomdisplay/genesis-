# Velocity Verlet

**Method identifier:** `velocity_verlet`
**Status:** Default integrator of GENESIS 0.1.0

## 1. Name and variant

Velocity Verlet, also called the Störmer Verlet scheme. It is equivalent to
the leapfrog written in position and velocity form. The implemented variant
evaluates the acceleration at the current positions once, advances the
positions, evaluates the acceleration at the new positions, and then
advances the velocities. The acceleration at the new positions is cached
for the next step, so a steady run costs one force evaluation per step.

## 2. Mathematical problem class

Separable Hamiltonian systems of the form H(p, q) = T(p) + V(q) with
position dependent forces. The Newtonian N body model of this version is
such a system.

## 3. Update equations

For step size h, positions x, velocities v, and accelerations a(x):

    a_n     = a(x_n)
    x_{n+1} = x_n + h * v_n + (h^2 / 2) * a_n
    a_{n+1} = a(x_{n+1})
    v_{n+1} = v_n + (h / 2) * (a_n + a_{n+1})

## 4. Order of accuracy

Second order on smooth problems. The convergence test measures the observed
order at a fixed evaluation time against the analytic circular solution and
asserts it within a tolerance window around two.

## 5. Stability considerations

The method is explicit. For the harmonic oscillator it is stable when the
step size h satisfies h times the angular frequency omega below two,
that is h < 2 / omega. The bound is about a third of the fastest orbital
period. A step size at or above that bound makes the discrete solution
unstable. Close encounters raise the required frequency and can demand a
much smaller step.

## 6. Conservation and geometric properties

For separable Hamiltonian systems the method is symplectic and self
adjoint in time. Symplecticity conserves a modified energy: the true energy
oscillates within a bounded band of order h^2 instead of drifting
monotonically, which the long run test observes. It does not conserve the
true energy exactly, remove phase error, or validate the model. Naively
changing the step size destroys the symplectic property; this version is
fixed step only.

## 7. Step size behavior

The step size is fixed and set by the configuration. The executed end time
is the step count times the step size. The run plan uses
`ceil(duration / time_step)` with a correction of four units in the last
place so that a duration which is an exact multiple of the step size does
not plan one step too many.

## 8. Error estimator

None. The method provides no local error estimate; step size selection is
the responsibility of the experimenter. Energy and momentum diagnostics
support the choice.

## 9. Implementation precision

IEEE 754 binary64 for all state and force values. The acceleration cache is
recomputed deterministically; a repeated run of one configuration produces
identical trajectory values on one build.

## 10. Verification tests

1. Convergence order at fixed evaluation time (`tests/numerical/`).
2. Circular orbit closure over one period.
3. Kepler periapsis return over one period.
4. Time reversal through a velocity flip.
5. Bounded energy error over twenty periods, contrasted with the drift of
   explicit Euler.

## 11. Known limitations

1. Fixed step; close encounters need a much smaller step or another method.
2. Phase error accumulates over long integrations.
3. The method verifies the mathematics, not the physics of a model.
4. A softened force must be paired with the consistent potential when
   computing energy; this version does so.

## 12. References

1. GENESIS.md sections 10.4 and 11, for the integration and error policy
   this page implements.
2. The founding specification lists survey references on symplectic
   integration under section 31.
