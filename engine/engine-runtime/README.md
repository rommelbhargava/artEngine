# engine-runtime

Status: Initial lifecycle coordinator implemented. Layer: 6. Target: `art_engine_runtime`.

## Purpose and ownership

Composition, startup/shutdown, frame lifecycle, command dispatch, configuration and safe-point coordination.

Runtime owns system instances; shutdown drains commands/tasks and GPU work before reverse-order destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core, task-executors, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command, renderer; optional animation, world-streaming, neural-runtime.

Lower modules never depend back on runtime. Backend construction is injected at the application composition root.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/engine-runtime/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

RUNTIME-001 now provides ordered startup, reverse-order shutdown, partial-failure
rollback, repeated start/stop, explicit lifecycle states, headless omission of GPU
stages, and a command queue drained only at explicit safe points. The focused
`art_engine_runtime_check` covers failure cleanup, safe-point mutation, and headless
shutdown behavior. `HeadlessService` is the public CPU-only composition façade for
CLI/MCP/editor clients and keeps scene/asset ownership inside runtime.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
