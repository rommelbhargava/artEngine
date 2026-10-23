# gpu-memory

Status: MEM-001 in progress. Layer: 3. Target: `art_gpu_memory`.

## Purpose and ownership

Persistent/transient allocation policy, uploads, readbacks, budgets, allocation statistics and frame retirement.

Manager owns heaps/allocation leases; reclamation waits for every relevant completion fence.

## Dependency contract

Allowed direct dependencies: core, diagnostics, rhi.

No renderer, scene or MCP; low-level allocation may be delegated through RHI without exposing QHWI.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/gpu-memory/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: MEM-001. Acceptance: Upload/readback integrity is verified; in-flight allocations are never reused early; budget failures are explicit.

`GpuMemory` now allocates backend-neutral RHI buffers under separate device-local,
upload and readback budgets. Upload and readback calls validate live lease identity,
memory class and bounds before forwarding to an `IDevice`; resource-only devices
return `Unsupported`. It defers `DestroyBuffer` until the supplied queue timeline
fence is complete and exposes live/pending-retirement statistics.
Lifecycle and transfer tests pass, and the viewer lighting subset now uses QHWI-backed shared
ownership through the resource-only IResourceDevice interface. See
[lighting ownership](../../docs/lighting-resource-ownership.md) for budgets,
fence completion, failure cleanup and the remaining broader MEM-001 scope.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
