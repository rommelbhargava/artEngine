# render-graph

Status: Planned implementation. Layer: 4. Proposed target: `art_render_graph`.

## Purpose and ownership

Logical resource versions, accesses, graph compilation, barriers, lifetimes, allocation and GPU execution plans.

Graph owns logical handles; memory manager owns physical storage. Imported resources retain external ownership.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core, rhi, gpu-memory.

No scene, renderer feature meanings, MCP or editor. It knows reads/writes, not shadows or AO.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/render-graph/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: RG-001, RG-002. Acceptance: Compiler tests detect undefined reads and cycles; graphics-queue execution has correct barriers and safe retirement.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
