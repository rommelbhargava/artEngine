# TG-002 — sequential executor validation

Verified 2026-10-14 on Windows x64, MSVC 19.37 and CMake 3.31.2.

- Task-only Debug configuration and build passed, including a separate public-header compilation check.
- `ctest --preset windows-task-only`: 30/30 tests passed. Seven executor cases cover deterministic lifecycle order and repeated runs, transitive dependency blocking with independent progress, initialization/execute failures, callback and cleanup exceptions, binding preflight without side effects, empty graphs, and diamond prerequisites retaining resources until consumption. The basic example is an additional CTest case.
- Existing core, diagnostics, graph, dependency-policy, failure-report and architecture checks passed in the same suite.
- The standalone source-subset check built and ran the lifecycle example in Debug and Release, without engine sources, Catch2 or downloads.
- Full-module configuration passed the architecture guard. The full-engine build/test suite was not rerun.
- `git diff --check` passed.

The [executor contract](../libs/task-executors/README.md) specifies caller-thread execution, preflight validation, error reporting and cleanup ordering. Internal allocation-failure unwinding is guarded in implementation but was not fault-injected in this ticket. No parallel or cancellation behavior is claimed; TG-003 remains the next task, and M1 remains in progress.
