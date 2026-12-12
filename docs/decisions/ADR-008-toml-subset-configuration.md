# ADR-008: TOML subset as the single configuration format

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 13.2 permits TOML or YAML for the human editable
configuration and requires exactly one format with a strict schema.
Introducing a general purpose configuration library for one fixed schema
would add a dependency that needs pinning, auditing, and integration
testing, while the schema needs only a small, fully known subset of TOML.

## Decision

The configuration format is a strict subset of TOML 1.0 defined in
[../user-guide/configuration-schema.md](../user-guide/configuration-schema.md):
comments, table headers, array of tables headers, string, integer, and
number values, and arrays of three numbers. A parser for exactly this
subset is part of the data layer. It rejects every other construct with
the offending line number and never guesses.

## Consequences

1. The schema is versioned and the version is validated first, so future
   formats are gated by the schema version rather than by parser leniency.
2. The parser is small enough to validate completely with the unit suite,
   including rejection cases for every excluded construct.
3. Users moving from full TOML must restrict their files to the documented
   subset; the validation command reports the first offending line.
4. Should the project later adopt a general TOML implementation, the
   schema, its tests, and the version gate carry over unchanged.
