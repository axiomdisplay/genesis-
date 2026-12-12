# Contributing to GENESIS

GENESIS accepts contributions in the categories of the founding
specification: documentation, tests, defect fixes, numerical methods,
scientific models, performance work, data and plotting tools, build and
packaging, and scientific validation fixtures.

## Build and test

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release --output-on-failure
```

A contribution is expected to pass the release build with warnings
enabled and treated as errors, and the full test suite. The sanitizer
presets `asan` and `ubsan` run the same suites for validation builds.

## What a contribution includes

Every contribution states its purpose and its basis. A contribution that
adds or changes a scientific model or numerical method includes:

1. The mathematical description.
2. References.
3. The assumptions.
4. Tests.
5. The expected numerical behavior.
6. Known limitations.
7. A reproducible example.

A change without tests and documentation is incomplete.

## Numerical expectations

Expected values in tests come from analytic references or published test
vectors, never from the current output of the implementation. Tolerances
are justified at each use site. A defect exposed by a test is fixed or
recorded; the test is not removed.

## Scientific claims

A contribution makes no claim of physical validation, discovery, or
superiority without evidence. The distinction between verification and
validation is maintained in all documentation.

## Data and dependencies

New dependencies require a decision record with the pinning, licensing,
and integration plan, per the engineering standard. Test datasets must
have documented provenance and compatible licenses; small deterministic
fixtures are preferred for routine checks.

## Changes to formats

Any change to the configuration or output schema requires a schema version
decision: compatible additions, deprecations, or breaking changes are
classified before the change is made, and readers reject versions they do
not support.
