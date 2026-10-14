# task-executors

Status: Planned implementation. Layer: 2. Proposed target: `art_task_executors`.

## Purpose and ownership

Sequential and thread-pool execution, queues, readiness, failure propagation and cooperative cancellation.

Executors own workers; execution context retains callback inputs until completion. Join precedes destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core.

No RHI, render-graph, renderer, scene or QHWI dependency.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/task-executors/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: TG-002, TG-003. Acceptance: Lifecycle is executed once; dependent tasks do not run after failure; independent tasks progress and shutdown joins workers.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
