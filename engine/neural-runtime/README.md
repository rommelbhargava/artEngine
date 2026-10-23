# neural-runtime

Status: NEURAL-001 complete; CPU fallback implementation available. Layer: 4. Target: `art_neural_runtime`.

## Purpose and ownership

Model registry, tensor descriptions, provider selection, inference requests, synchronization and profiling.

Runtime owns model/provider sessions; tensor buffers have explicit ownership and asynchronous completion lifetimes.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core.

No mandatory RHI or QHWI dependency. Optional neural-rhi-interop is a separate target; CPU fallback stays standalone.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/neural-runtime/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

NEURAL-001 delivers a standalone CPU inference path with explicit tensor shape/value ownership, provider selection, sigmoid validation workload, and elapsed timing. It has no graphics dependency and is covered by `art_neural_runtime_check`.

Remaining: NEURAL-002 provider capability and optional hardware/RHI interop evaluation; NEURAL-003 measured renderer integration.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
