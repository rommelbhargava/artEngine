# TG-004 — task benchmark validation

Measurements captured 2026-10-14; completion verified 2026-10-15. Windows x64, AMD Ryzen 7 5800X (8 cores / 16 logical processors), MSVC 19.37.32824, CMake 3.31.2, Release configuration. Executor instrumentation baseline: d7e6757; benchmark source is delivered with this report.

Two runs of `art_task_benchmark 256 7 2000 4` produced 30 rows each with matching checksums and event counts. Raw results: [first run](benchmarks/tg004-release.csv), [repeat](benchmarks/tg004-release-repeat.csv). Warmup: one per case; measured samples: seven. See the [methodology](../examples/task-benchmark/README.md) for timer boundaries and interpretation.

First-run wide graph, tracing disabled:

| Work iterations | Direct median ms | Sequential median ms | Pool median ms |
|---|---:|---:|---:|
| 0 | 0.0007 | 0.0602 | 0.3285 |
| 2000 | 0.5401 | 0.4804 | 0.3487 |

Tiny tasks show substantial pool startup/scheduling overhead. The CPU-work case benefits from parallel execution in this sample. These are local measurements, not universal speedup guarantees. Short timings and background load can produce signed deltas below zero even for sequential work.

The benchmark builds with BUILD_TESTING=OFF and ART_ENABLE_ENGINE=OFF, requiring neither Catch2 nor graphics. Invalid zero-valued arguments fail. The task-only Debug headless suite passed 42/42 including tracing, standalone execution and benchmark smoke. CI now enables benchmark smoke in its task-only job. Both root architecture validations remain intact, including validation after the optional benchmark target.

TG-001 through TG-004 now satisfy M1: graph validation, sequential lifecycle, bounded parallel execution, cooperative cancellation, joined shutdown, correlated diagnostics and repeatable workloads. GPU/backend and engine-wide performance work remains outside this milestone.
