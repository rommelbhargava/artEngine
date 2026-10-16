# Standalone task benchmark

Build without the engine or test dependencies:

```powershell
cmake -S . -B out/build/task-benchmark-release -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF -DART_ENABLE_ENGINE=OFF -DART_BUILD_TASK_BENCHMARKS=ON
cmake --build out/build/task-benchmark-release --config Release --target art_task_benchmark
./out/build/task-benchmark-release/examples/task-benchmark/Release/art_task_benchmark.exe 256 7 2000 4
```

Arguments: nodes, measured repetitions, CPU work iterations, workers (all positive). Defaults: 256, 7, 2000, 4. Every invocation also measures zero-work tasks. Fixed wide, chain and fan-out/fan-in diamond graphs use deterministic integer work and verify checksums on every run. One untimed warmup precedes each measured case. Graph construction/compilation is outside timing. Repeated runs produce the same checksums and event counts; timing varies with machine load.

CSV reports median/p95 milliseconds, nanoseconds per task, tasks per second and signed nanoseconds per task relative to direct callback traversal. Timing includes Run setup, callback copying, result storage, cleanup, checksum validation and (for pools) thread startup/join. This is end-to-end overhead, not isolated scheduler instruction cost. The direct baseline includes callback traversal and checksum validation but no executor bookkeeping. Negative deltas can reflect parallel speedup or measurement noise; they are not negative intrinsic overhead.

Tracing-off and Debug counting-sink cases are separate. Events include warmup and must equal 8 * nodes * (repetitions + 1) for each successful executor case; mismatches fail the benchmark. p95 uses nearest rank; seven samples provide only a coarse tail estimate. CI runs a small correctness smoke case when benchmarks and testing are enabled; no machine-dependent timing threshold is enforced.

[Recorded measurements](../../docs/task-benchmark-validation.md). The engine-wide benchmark application remains PERF-001; this example intentionally depends only on the generic task stack.
