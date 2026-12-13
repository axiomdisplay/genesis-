# ADR-015: Benchmark scope and deferred regression gating

**Status:** Accepted
**Date:** 2026-12-13
**Rule interaction:** IC23 sections 13.1, 13.2, 13.4, 13.5, and 16 item
10; GENESIS.md sections 21.1, 21.3, and 26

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
   each, with deterministic initial states. Following the claim content
   list of GENESIS.md section 21.1, each case discards one warm up run and
   measures five repetitions; the command prints the software identity,
   the compiler with its version, the build type, the operating system,
   the target processor, the executing processor model where the system
   reports one, the backend, the thread count, the precision, the
   integrator, the warm up and repetition policy, the timing method
   (wall clock of `std::chrono::steady_clock` and process CPU time of
   `std::clock`, both around the complete run of a case), and the
   statistical summary, which reports the median and the minimum of the
   measured repetitions. Following the metric list of GENESIS.md section
   21.3, the table records the wall clock time, the CPU time, the time per
   integration step, the steps per second, the bodies processed per
   second, the force evaluations, the pair interactions, and the error
   relative to a reference, reported as the relative drift of the total
   energy against its initial value. The machine load during the
   measurement is recorded by the operator alongside the numbers, which
   the command states in its output.
2. Memory consumption measurement remains deferred to the Phase 6
   methodology, which schedules memory measurements. This is a scoped
   deviation from IC23 section 13.2 and the memory row of GENESIS.md
   section 21.3, justified by the absence of any performance claim in
   this version; the run plan already bounds the recorded output size
   before a run starts.
3. Automated performance regression gating is deferred until the Phase 6
   benchmark infrastructure exists. This is a scoped deviation from IC23
   section 16 item 10, justified by measurement noise on shared runners
   and by the absence of any performance claim in this version, which
   keeps DIRECTIVE 010 satisfied.
4. The hardware matrix of IC23 section 13.5 is not exercised in this
   version: the continuous integration runs on one ordinary runner class,
   and no performance claim is made for any hardware class. This is a
   scoped deviation, reevaluated when the Phase 6 infrastructure
   publishes results across hardware classes, as GENESIS.md section 21.7
   requires.
5. Profile guided optimization is not evaluated in this version because
   the direct solver has no optimization target yet; it is a Phase 6
   evaluation criterion together with the layout benchmarks.

## Consequences

1. A performance claim may not be made until the benchmark methodology of
   GENESIS.md section 21 is published with a recorded baseline.
2. The deviations are reevaluated at the v0.5 milestone, when the benchmark
   harness, the baseline record, and the gating policy are due.
3. Manual benchmark comparisons between builds remain available through
   the command and are reproducible through its deterministic cases.
