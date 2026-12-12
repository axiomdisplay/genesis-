# Security policy

## Supported versions

| Version | Supported |
|---|---|
| 0.1.x | Yes. |

## Reporting a defect

Report suspected security defects through the private reporting channel
of the hosting platform, not through the public tracker. Reports are
answered as soon as practical.

## Input handling

GENESIS treats every file it reads as untrusted input:

1. Configuration and output files are size bounded before reading.
2. Text is validated as UTF-8 before parsing.
3. Structure, nesting depth, and counts are bounded before allocation
   proportional to the content.
4. Schema versions are checked before interpretation.
5. Values are validated against the documented ranges; nothing is
   silently replaced.
6. Experiment files carry data only; they are never executed.

## Resource limits

Runs and reads are bounded by the documented limits: body count, step
count, sample count, output size, and wall clock duration. The defaults
are conservative and can be tightened for constrained environments.

## Scope

The checksum in the provenance record detects accidental corruption and
is not a security mechanism. Cryptographic needs require established,
audited implementations and a decision record.
