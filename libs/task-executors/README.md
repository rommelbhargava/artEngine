# task-executors

Status: TG-002 sequential executor implemented; TG-003 thread pool and cancellation pending. Layer: 2. Target: `art_task_executors` (`art::task_executors`). Allowed dependencies: core, diagnostics, task-core. No graphics or scene dependencies.

## Sequential execution contract

Public API: `include/art/task-executors/SequentialExecutor.hpp`.

`SequentialExecutor::Run(compiledGraph, bindings)` is synchronous and runs all callbacks on its caller's thread. Supply exactly one binding per node with a required execute callback; initialize and cleanup are optional successful no-ops. Bindings may be in any order. Missing, duplicate, foreign, invalid or incomplete bindings return an outer `InvalidArgument` before any callback runs. Callback objects are copied before execution; captured references remain the caller's lifetime responsibility. Keep the compiled graph alive and unmodified until Run returns.

Tasks follow the compiled deterministic order. Each task initializes only after all prerequisites have completed successfully, then executes once. An initialization failure skips that task's execute and cleanup. An execution failure still schedules its cleanup. Failed prerequisites block dependent initialization/execution transitively; independent branches continue. Blocked tasks report `Cancelled` with `FailurePhase::Dependency` and a `DependencyFailed` error identifying a direct unsuccessful prerequisite. This is dependency blocking, not a user cancellation API.

Every successfully initialized task cleans up exactly once, in reverse initialization order after all execution attempts. This preserves prerequisite-owned resources for dependents. Cleanup failure does not stop remaining cleanup. It is recorded separately in `cleanup_error`, preserving the primary error and execution state. Consequently a node can be `Completed` with a cleanup error; `ExecutionReport::Succeeded()` checks both. Cleanup errors occur after execution and do not retroactively block completed dependents.

Callback-returned errors retain their code/message/context. Standard and unknown callback exceptions are converted to task errors with `DependencyFailed` and their lifecycle phase. An initialization callback that fails or throws must release its own partial acquisitions; cleanup runs only after successful initialization.

The outer Result succeeds when execution produced a report, even if tasks failed. Inspect `Succeeded()` and per-task outcomes (in insertion order). No callbacks receive mutable executor state; intermediate Initialized/Ready/Running states are internal. Each Run starts fresh. The executor is stateless; overlapping calls require caller synchronization of shared callback inputs.

Container/string allocations and callback copying may throw. Bookkeeping is allocated before callbacks. If an executor allocation fails during error reporting, an unwind guard still attempts all pending cleanup once and suppresses cleanup exceptions during unwinding. Complete memory exhaustion does not guarantee a report. No worker threads, background lifetimes, cancellation token or parallel scheduling are introduced here.

## Example and validation

[task-graph-basic](../../examples/task-graph-basic/main.cpp) prepares a value, consumes it after its prerequisite and verifies final cleanup. With BUILD_TESTING enabled, build target `art_task_graph_basic`; CTest runs it. The architecture independence check also builds/runs this example from only the four low-level module sources without Catch2 or downloads.

See [TG-002 validation](../../docs/sequential-executor-validation.md), [backlog](../../TASKS.md) and [ADR-003](../../docs/adr/ADR-003-generic-tasks.md).
