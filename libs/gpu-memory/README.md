# gpu-memory

Status: Planned implementation. Layer: 3. Proposed target: `art_gpu_memory`.

## Purpose and ownership

Persistent/transient allocation policy, uploads, readbacks, budgets, allocation statistics and frame retirement.

Manager owns heaps/allocation leases; reclamation waits for every relevant completion fence.

## Dependency contract

Allowed direct dependencies: core, diagnostics, rhi.

No renderer, scene or MCP; low-level allocation may be delegated through RHI without exposing QHWI.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/gpu-memory/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: MEM-001. Acceptance: Upload/readback integrity is verified; in-flight allocations are never reused early; budget failures are explicit.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
