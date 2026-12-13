# ADR-014: Array of structures body layout

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 12.2 permits either an array of structures or a
structure of arrays for the first implementation and requires the choice
to be justified by benchmarks rather than style. Section 9.2 states that
the first implementation may use an array of body structures for clarity.
No benchmark infrastructure exists in version 0.1.

## Decision

Bodies are stored as an array of structures: one `Body` value holds the
mass, position, and velocity of one body. The position of the decision is
recorded here and the layout is treated as an implementation detail behind
the force evaluator and the integrators.

## Consequences

1. The state is natural to read, copy, and validate, which serves the
   clarity goal of the reference implementation.
2. The layout may be less favorable for vectorized force loops. The
   change to a structure of arrays, when benchmarked, is local to the
   evaluator and the integrators: the state does not appear in the public
   configuration or output schema.
3. Instruction level optimization of the force loop, including compiler
   auto vectorization, is evaluated together with the layout under the
   Phase 6 benchmark methodology; no claim about it is made now.
4. Any future layout change requires benchmark evidence under the rules of
   GENESIS.md section 21 and its own decision record.
