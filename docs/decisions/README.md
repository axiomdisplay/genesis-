# Decision records

This directory holds the accepted decision records of the repository.

The founding document proposes its own initial architecture decisions in
GENESIS.md section 32 with the identifiers ADR-001 to ADR-010. The records
in this directory form a separate series that the repository numbers
independently from 007 onward, so the two series reuse numbers with
different subjects. To keep references unambiguous, project documents cite
a record of this directory as `ADR-nnn` and a proposal of the founding
document as `GENESIS ADR-nnn`; an unqualified citation always denotes a
record of this directory.

| Record | Subject |
|---|---|
| ADR-007 | C++23 baseline with the GCC and Clang warning set |
| ADR-008 | TOML subset configuration schema |
| ADR-009 | JSON output format |
| ADR-010 | No external dependencies |
| ADR-011 | Serial CPU execution |
| ADR-012 | Minimal internal test harness |
| ADR-013 | FNV-1a checksum |
| ADR-014 | Array of structures body layout |
| ADR-015 | Benchmark scope and deferred regression gating |
