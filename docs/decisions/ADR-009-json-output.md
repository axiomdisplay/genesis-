# ADR-009: JSON output for version 0.1

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 13.5 permits a simpler output format than HDF5 for the
first prototype when it reduces implementation complexity, while section
13.2 permits JSON for interoperable metadata. The first experiments are
small systems with modest sample counts.

## Decision

The experiment record is a single JSON document with the schema defined
in [../user-guide/output-format.md](../user-guide/output-format.md). The
writer emits numbers in the shortest exact round trip representation, and
the loader validates structure, schema version, and bounds before
building the record. HDF5 remains the candidate for large trajectory
storage and can be introduced when structured storage becomes necessary,
without changing the configuration schema.

## Consequences

1. The record is readable with any JSON library, which serves the Python
   analysis path of GENESIS.md section 15.
2. The output size estimate is part of the run plan, so a JSON run is
   bounded by the configured limits.
3. The reader treats files as untrusted input: sizes, depth, and counts
   are bounded before parsing or allocation.
4. Large runs pay a size premium compared with binary storage. The sample
   limit and the size estimate bound that cost, and the tradeoff is
   revisited when HDF5 is introduced.
