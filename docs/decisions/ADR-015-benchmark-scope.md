# ADR-015: Benchmark scope and deferred regression gating

**Status:** Accepted
**Date:** 2026-12-13
**Rule interaction:** IC23 sections 13.1, 13.4, and 16 item 10

## Context

IC23 requires benchmarks with recorded baselines for performance sensitive
changes and performance regression checks on every change. GENESIS.md
section 26 schedules the benchmark infrastructure for Phase 6 and section
2.3 schedules the benchmark harness for the v0.5 release. The two founding
documents conflict, and IC23 section 17 requires an explicit deviation
record rather than silence.

## Decision

1. The command `genesis benchmark gravity` implements the small benchmark
   cases of GENESIS.md section 21.2: 2, 3, 10, and 100 bodies, 100 steps
   each, with deterministic initial states. It reports wall clock seconds,
   force evaluations, pair interactions, and steps per second, and prints
   the software identity, the compiler with its version, the build type, and
   the run configuration as required by section 21.1. The operator records
   hardware and machine load alongside the numbers, which the command states
   in its output.
2. Automated performance regression gating is deferred until the Phase 6
   benchmark infrastructure exists. This is a scoped deviation from IC23
   section 16 item 10, justified by measurement noise on shared runners and
   by the absence of any performance claim in this version, which keeps
   DIRECTIVE 010 satisfied.
3. Memory consumption measurement is deferred to the same Phase 6
   methodology, which schedules memory measurements. This is a scoped
   deviation from IC23 section 13.2 and GENESIS.md section 21.3, justified
   the same way: this version publishes no performance claim, and the run
   plan already bounds the recorded output size before a run starts.
4. Profile guided optimization is not evaluated in this version because the
   direct solver has no optimization target yet; it is a Phase 6
   evaluation criterion together with the layout benchmarks.

## Consequences

1. A performance claim may not be made until the benchmark methodology of
   GENESIS.md section 21 is published with a recorded baseline.
2. The deviations are reevaluated at the v0.5 milestone, when the benchmark
   harness, the baseline record, and the gating policy are due.
3. Manual benchmark comparisons between builds remain available through
   the command and are reproducible through its deterministic cases.
