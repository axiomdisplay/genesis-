# ADR-011: Serial CPU execution for version 0.1

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 12.1 requires the serial reference path to be tested
before any threading is introduced, and ADR-005 of the founding document
defers accelerators until a CPU reference is verified. Parallel force
evaluation changes floating point summation order and therefore
reproducibility, which must be a deliberate, measured decision later.

## Decision

The execution layer of GENESIS 0.1.0 is a serial CPU backend. The
configuration accepts exactly `backend = "cpu"` and `threads = 1`; any
other value is rejected with an explanation. Provenance records the
backend and the thread count.

## Consequences

1. The verified reference path exists: repeated runs are bitwise
   identical on one build, which the integration suite asserts.
2. Large runs are bounded by single thread performance; the resource
   limits make that cost explicit.
3. A parallel backend must define its reduction order and its
   reproducibility level before it is accepted, as GENESIS.md section 12.3
   requires.
