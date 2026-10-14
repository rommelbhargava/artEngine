# engine-runtime

Status: Planned implementation. Layer: 6. Proposed target: `art_engine_runtime`.

## Purpose and ownership

Composition, startup/shutdown, frame lifecycle, command dispatch, configuration and safe-point coordination.

Runtime owns system instances; shutdown drains commands/tasks and GPU work before reverse-order destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core, task-executors, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command, renderer; optional animation, world-streaming, neural-runtime.

Lower modules never depend back on runtime. Backend construction is injected at the application composition root.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/engine-runtime/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: RUNTIME-001. Acceptance: Partial startup failure unwinds safely; repeated startup/shutdown works; network threads cannot mutate scene.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
