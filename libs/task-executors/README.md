# task-executors

Status: TG-002 sequential executor and TG-003 thread pool/cancellation implemented. Layer: 2. Target: `art_task_executors` (`art::task_executors`). Allowed dependencies: core, diagnostics, task-core. No graphics or scene dependencies.

## Sequential execution contract

Public API: `include/art/task-executors/SequentialExecutor.hpp`.

`SequentialExecutor::Run(compiledGraph, bindings)` is synchronous and runs all callbacks on its caller's thread. Supply exactly one binding per node with a required execute callback; initialize and cleanup are optional successful no-ops. Bindings may be in any order. Missing, duplicate, foreign, invalid or incomplete bindings return an outer `InvalidArgument` before any callback runs. Callback objects are copied before execution; captured references remain the caller's lifetime responsibility. Keep the compiled graph alive and unmodified until Run returns.

Tasks follow the compiled deterministic order. Each task initializes only after all prerequisites have completed successfully, then executes once. An initialization failure skips that task's execute and cleanup. An execution failure still schedules its cleanup. Failed prerequisites block dependent initialization/execution transitively; independent branches continue. Blocked tasks report `Cancelled` with `FailurePhase::Dependency` and a `DependencyFailed` error identifying a direct unsuccessful prerequisite. This is dependency blocking, not a user cancellation API.

Every successfully initialized task cleans up exactly once, in reverse initialization order after all execution attempts. This preserves prerequisite-owned resources for dependents. Cleanup failure does not stop remaining cleanup. It is recorded separately in `cleanup_error`, preserving the primary error and execution state. Consequently a node can be `Completed` with a cleanup error; `ExecutionReport::Succeeded()` checks both. Cleanup errors occur after execution and do not retroactively block completed dependents.

Callback-returned errors retain their code/message/context. Standard and unknown callback exceptions are converted to task errors with `DependencyFailed` and their lifecycle phase. An initialization callback that fails or throws must release its own partial acquisitions; cleanup runs only after successful initialization.

The outer Result succeeds when execution produced a report, even if tasks failed. Inspect `Succeeded()` and per-task outcomes (in insertion order). No callbacks receive mutable executor state; intermediate Initialized/Ready/Running states are internal. Each Run starts fresh. The executor is stateless; overlapping calls require caller synchronization of shared callback inputs.

Container/string allocations and callback copying may throw. Bookkeeping is allocated before callbacks. If an executor allocation fails during error reporting, an unwind guard still attempts all pending cleanup once and suppresses cleanup exceptions during unwinding. Complete memory exhaustion does not guarantee a report. These statements describe SequentialExecutor; the separate ThreadPoolExecutor contract follows.

## Example and validation

[task-graph-basic](../../examples/task-graph-basic/main.cpp) prepares a value, consumes it after its prerequisite and verifies final cleanup. With BUILD_TESTING enabled, build target `art_task_graph_basic`; CTest runs it. The architecture independence check now builds/runs the parallel example from only the four low-level module sources without Catch2 or downloads.

See [TG-002 validation](../../docs/sequential-executor-validation.md), [backlog](../../TASKS.md) and [ADR-003](../../docs/adr/ADR-003-generic-tasks.md).

## Thread pool and cooperative cancellation

Public API: `ThreadPoolExecutor.hpp`. Construct with a positive worker limit, then call synchronous `Run(graph, bindings, stopToken)`. Each invocation creates up to min(limit, task count) workers, reuses those workers for ready tasks and joins every worker before cleanup or return. Empty graphs need no workers. The executor owns no background work between calls; caller must retain the executor, graph and captured inputs until Run returns. Concurrent Run calls are independent and each has its own worker limit.

Parallel bindings use initialize/execute callbacks accepting `std::stop_token`. Execute is required; initialize and cleanup are optional. Complete binding validation and callback copying happen before workers start. A startup gate prevents callback side effects if thread creation fails; created workers are joined before the exception propagates. Thread creation/allocation failure is not fault-injected in the current tests.

A task is claimed only after all its prerequisites are terminal. Failed prerequisites block initialization transitively; independent branches continue. Scheduler locking publishes prerequisite callback writes before dependent callbacks run. Callers must synchronize data shared by independent callbacks. Initialization and execution for one node run on the same worker; callbacks run outside the scheduler lock. Worker assignment and independent completion order are unspecified. Selection scans compiled order and prerequisite states under a mutex; this favors simplicity over throughput and may cost O(V*(V+E)) over a run. Benchmark-driven scheduler optimization belongs to TG-004.

Cancellation is cooperative at claim and post-initialization checkpoints. A request racing a checkpoint may allow the next callback to start; the callback receives the requested token. Tasks skipped by cancellation report Cancelled / FailurePhase::Cancellation / ErrorCode::Cancelled. A callback returning ErrorCode::Cancelled reports Cancelled with its Initialize or Execute phase. Dependency-blocked tasks report Cancelled / Dependency / DependencyFailed. Observed global cancellation takes precedence over dependency blocking. Active callbacks that return success remain Completed even if cancellation was requested while they ran. Run waits for callbacks that ignore their token; there is no forced interruption or bounded shutdown latency.

Successful initialization always schedules exactly one cleanup, including when cancellation prevents execution. Failed initialization must release its own partial resources. After joining workers, cleanup runs on the Run caller's thread in reverse compiled topological order, preserving dependent-before-prerequisite lifetime. This differs from worker-thread initialization: thread-affine resources must account for that contract. Cleanup receives no stop token and continues through errors/exceptions. Primary errors and cleanup_error remain separate; Succeeded() checks both. Parallel callback exceptions are contained as task errors. Executor-internal exceptions request cooperative stop, join workers, attempt remaining cleanup, then propagate; allocation failures may prevent producing a report.

The standard platform `Threads::Threads` target is an approved private dependency. No third-party runtime library is added. The standalone source-subset check now runs [task-graph-parallel](../../examples/task-graph-parallel/main.cpp). See [TG-003 validation](../../docs/thread-pool-validation.md).

## Optional execution tracing

Both Run APIs accept an optional final `const diagnostics::Diagnostics*`; retain that context until Run returns. Null emits no events. Enable Debug level to observe successful transitions; failure and cleanup-error events use Error level.

Category is `task.execution`. A fresh process-local correlation_id identifies each accepted Run; task_domain, task_index and task_generation identify the complete TaskId. task.transition reports Created, Initialized, Ready, Running and terminal states. task.initialize.begin and task.cleanup.begin/end mark lifecycle boundaries. The phase field distinguishes initialize, execute, dependency, cancellation and cleanup failures. Error events retain error_code, error_message and original context under error.* keys. Invalid binding preflight and empty graphs produce no events. Run-ID exhaustion can yield zero correlation, following the core allocator limitation.

Sinks run synchronously outside scheduler locks on the emitting thread. Pool sinks must be thread-safe and must not wait for the same execution to progress. Per-task ordering and prerequisite-terminal-before-dependent-initialization ordering are preserved; independent task events can interleave. Group by run ID and complete task identity. Cleanup events run on the caller thread after workers join.

Tracing is best effort: allocation/sink failures never replace task results. Exception-unwind fallback cleanup is untraced; resource exhaustion can leave incomplete event sequences. Null/filtered contexts avoid event construction. Enabled tracing changes timing; executors discard diagnostic delivery reports.
