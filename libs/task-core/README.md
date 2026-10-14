# task-core

Status: Planned implementation. Layer: 1. Proposed target: `art_task_core`.

## Purpose and ownership

Task IDs, nodes, dependency edges, lifecycle/state descriptions, graph validation, cycle detection and topological ordering.

TaskGraph owns nodes and edges; handles are scoped to a graph. Compiled graph descriptions are immutable during execution.

## Dependency contract

Allowed direct dependencies: core, diagnostics.

No worker threads, executor, graphics API, resource, scene or rendering concepts.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/task-core/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: TG-001. Acceptance: Standalone graph tests cover empty graphs, diamonds, missing IDs, cycles and stable ordering without graphics.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
