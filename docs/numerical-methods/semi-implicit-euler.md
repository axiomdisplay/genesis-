# Semi implicit Euler

**Method identifier:** `semi_implicit_euler`
**Status:** Comparison method in GENESIS 0.1.0

## 1. Name and variant

Semi implicit Euler, also called symplectic Euler. The implemented variant
updates the velocity first with the acceleration at the current positions,
then updates the position with the new velocity.

## 2. Mathematical problem class

Separable Hamiltonian systems; provided for comparison against the default
integrator.

## 3. Update equations

    v_{n+1} = v_n + h * a(x_n)
    x_{n+1} = x_n + h * v_{n+1}

## 4. Order of accuracy

First order on smooth problems. The convergence test measures the observed
order at a fixed evaluation time.

## 5. Stability considerations

The method is explicit and, for the harmonic oscillator, stable under the
same bound as Velocity Verlet: the step size times the angular frequency
must stay below two. The practical difference to Velocity Verlet is not the
stability bound but the error per step: a first order scheme needs a much
smaller step for the same accuracy.

## 6. Conservation and geometric properties

Symplectic, not self adjoint. Energy oscillates within a bounded band as
for all symplectic methods, but the band is wider than that of Velocity
Verlet at the same step size because the order is lower.

## 7. Step size behavior

Fixed step set by the configuration, with the same planning rule as the
default integrator.

## 8. Error estimator

None.

## 9. Implementation precision

IEEE 754 binary64 for all state and force values.

## 10. Verification tests

The convergence suite measures the first order behavior at a fixed
evaluation time away from a full orbit period, where the leading error term
of this method is visible.

## 11. Known limitations

First order accuracy makes it a comparison method only. GENESIS.md section
10.3 requires the variant to be documented; this page is that record.

## 12. References

1. GENESIS.md section 10.3, which this page implements.
