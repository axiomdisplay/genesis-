# ADR-010: No external dependencies for the core

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 22.3 lists Eigen, GoogleTest, pybind11, and HDF5 as
candidate dependencies, none of them required for the first prototype.
IC23 sections 11.5 and 14.2 require dependencies to be pinned, scanned, and
reproducibly acquired, and section 14.1 requires every dependency to
justify its cost. The gravity module needs three component vectors, not a
matrix package; GENESIS.md section 7.2 forbids a thin wrapper that merely
duplicates an existing library.

## Decision

GENESIS 0.1.0 has no external dependencies. Linear algebra is the
documented three component vector, which adds validation semantics and a
stable interface rather than duplicating a library. The test harness is
the small framework in `tests/support/`. Output is JSON. The plotting
example depends on matplotlib and belongs to the example, not to the
engine.

## Consequences

1. The build has no acquisition, pinning, or integration surface, which
   keeps the conformance build reproducible.
2. The decision must be revisited when a module genuinely needs general
   linear algebra, structured binary storage, or Python bindings; each of
   those adoptions requires its own record with the pinning plan.
3. The direct evaluator remains O(N^2); this does not change with or
   without Eigen, since the cost is the pairwise loop itself.
