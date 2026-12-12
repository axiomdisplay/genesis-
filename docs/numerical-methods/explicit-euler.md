# Explicit Euler

**Method identifier:** `explicit_euler`
**Status:** Comparison method in GENESIS 0.1.0

## 1. Name and variant

Explicit Euler applied to the first order form of the system.

## 2. Mathematical problem class

Non stiff first order systems. Provided for comparison; not intended for
conservative orbital simulation.

## 3. Update equations

    x_{n+1} = x_n + h * v_n
    v_{n+1} = v_n + h * a(x_n)

## 4. Order of accuracy

First order on smooth problems. The convergence test measures the observed
order at a fixed evaluation time.

## 5. Stability considerations

The method is explicit and not symplectic. Applied to a circular orbit its
energy drifts systematically upward; the long run test observes the drift
and contrasts it with the bounded band of the default integrator. GENESIS.md
section 10.2 forbids this method as a default orbital integrator, and the
configuration schema makes `velocity_verlet` the default.

## 6. Conservation and geometric properties

None of the geometric structure of the exact flow is preserved.

## 7. Step size behavior

Fixed step set by the configuration, with the same planning rule as the
default integrator.

## 8. Error estimator

None.

## 9. Implementation precision

IEEE 754 binary64 for all state and force values.

## 10. Verification tests

The convergence suite measures the first order behavior at a fixed
evaluation time, and the long run test documents the energy drift.

## 11. Known limitations

Unsuitable for long term conservative orbital simulation. The method is
included because comparison between methods is a legitimate verification
device and because its documented failure behavior is itself instructive.

## 12. References

1. GENESIS.md section 10.2, which this page implements.
