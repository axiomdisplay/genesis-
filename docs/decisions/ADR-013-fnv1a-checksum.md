# ADR-013: FNV-1a checksum for input integrity

**Status:** Accepted
**Date:** 2026-12-13

## Context

GENESIS.md section 14.2 requires input file hashes in provenance where
appropriate, and section 13.6 permits checksums for selected artifacts.
IC23 section 11.4 bans custom cryptographic algorithms and requires
established implementations for cryptographic needs.

## Decision

The provenance records the FNV-1a 64 bit checksum of the configuration
file together with the algorithm identifier `fnv1a64`. FNV-1a is a
published, non cryptographic checksum with reference test vectors; the
implementation is a few lines over the published algorithm and its vectors
are part of the unit suite.

## Consequences

1. The value detects accidental corruption of an input file.
2. It provides no security property and no collision resistance against
   deliberate modification; the identifier in the record makes the
   algorithm explicit so no reader mistakes it for one.
3. Cryptographic signing of experiments, if ever needed, requires an
   established implementation and its own decision record.
