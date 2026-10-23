# benchmark

Status: PERF-001 complete. Layer: 7. Runner: `scripts/Run-Benchmark.ps1`.

## Purpose and ownership

Reproducible CPU graph and rendering workloads with machine-readable timing and memory output.

Runner owns workload configs and result captures; warmup/sample policies are explicit.

## Dependency contract

Allowed direct dependencies: engine-runtime, engine-command, diagnostics; standalone task-executors configurations.

No hidden engine state or optimization conclusions without measurements.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/benchmark/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Run the real QHWI baseline from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-Benchmark.ps1 -Warmup 2 -Samples 5
```

The runner launches the fixed 640x360 punctual-light glTF scene on the selected
D3D12 adapter, records CPU record/fence/present timing, QHWI GPU timing, FPS and
shared-memory bytes, then exports p50/p95 JSON with the revision, backend,
hardware, warmup and sample counts. Output is written to
`out/benchmarks/viewer-baseline.json`; timing comparisons use the documented
same-adapter tolerance because desktop load affects absolute timings.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

TG-004 supplies the independent [CPU task benchmark](../../examples/task-benchmark/README.md); PERF-001 adds the engine-wide GPU/viewer baseline.
