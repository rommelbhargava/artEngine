# render-graph

Status: RG-001 and RG-003 complete; RG-002 execution integration in progress. Layer: 4. Target: `art_render_graph`.

## Purpose and ownership

Logical resource versions, accesses, graph compilation, barriers, lifetimes, allocation and GPU execution plans.

Graph owns logical handles; memory manager owns physical storage. Imported resources retain external ownership.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core, rhi, gpu-memory.

No scene, renderer feature meanings, MCP or editor. It knows reads/writes, not shadows or AO.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/render-graph/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: RG-001, RG-002. Acceptance: Compiler tests detect undefined reads and cycles; graphics-queue execution has correct barriers and safe retirement.

`RenderGraph` compiles imported and transient resource access declarations into
a stable topological pass plan with explicit per-resource first/last-use
lifetimes and ownership. It rejects unknown resources, transient reads before a
write, invalid explicit dependencies and dependency cycles. Buffer and texture
transient allocations reuse compatible disjoint lifetimes and retire behind a
submission fence. `GraphExecutor::Execute` records both resource types on one
queue; broader frame/device lifecycle integration remains RG-002 work.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

`GraphExecutor::Record` supports typed borrowed buffer/texture bindings and pass
callbacks inside an already-recording RHI list. It validates before emitting work,
derives ordering barriers and propagates recording failures without submitting.
See [shared QHWI graph recording](../../docs/graph-recording.md) for ownership,
validation and the remaining allocation/retirement integration.

`GraphResources::Cancel` releases unsubmitted allocations during partial setup
cleanup. The viewer lighting subset realizes graph buffers through shared QHWI
resource ownership; see [validation](../../docs/lighting-resource-ownership.md).
