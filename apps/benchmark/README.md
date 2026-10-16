# benchmark

Status: Planned implementation. Layer: 7. Proposed target: `art_benchmark`.

## Purpose and ownership

Reproducible CPU graph and rendering workloads with machine-readable timing and memory output.

Runner owns workload configs and result captures; warmup/sample policies are explicit.

## Dependency contract

Allowed direct dependencies: engine-runtime, engine-command, diagnostics; standalone task-executors configurations.

No hidden engine state or optimization conclusions without measurements.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/benchmark/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: PERF-001. Acceptance: Repeated fixed workloads export environment, revision, warmup, samples, percentiles and memory metrics.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

TG-004 supplies the independent [CPU task benchmark](../../examples/task-benchmark/README.md); this engine-wide application's PERF-001 scope remains pending.
