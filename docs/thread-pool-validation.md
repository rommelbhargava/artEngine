# TG-003 — thread pool validation

Verified 2026-10-14 on Windows x64, MSVC 19.37, CMake 3.31.2.

- Task-only Debug configure and build passed, including standalone public header compilation.
- Full headless suite: 38/38 passed, including all earlier behavioral/architecture checks, seven new pool cases and the parallel example.
- Barrier-controlled independent tasks prove actual overlap with a worker limit of two and prerequisite publication before dependent execution.
- Failure tests cover initialization failure, thrown execution/cleanup exceptions, transitive blocking and independent branch progress.
- Cancellation tests cover pre-start cancellation, cancellation during initialization, external cancellation of an active callback and skipping queued work. A controlled blocking callback proves Run waits for noncooperative work and cleans on its caller thread.
- Empty/invalid inputs, reverse dependency cleanup and ten repeated runs pass.
- Standalone parallel source-subset example built and ran in Debug and Release without engine sources, Catch2 or downloads.
- Full-module configure passed. Full-engine compilation and tests were not rerun.

No thread sanitizer was available/run; no throughput claims are made. Worker startup and allocator failures have guarded implementation paths but were not fault-injected. Scheduling performance and task instrumentation remain TG-004. M1 remains in progress.

See the [executor contract](../libs/task-executors/README.md) for worker/cleanup affinity, stop-token race semantics, lifetime and exception guarantees.
