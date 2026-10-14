# neural-runtime

Status: Planned implementation. Layer: 4. Proposed target: `art_neural_runtime`.

## Purpose and ownership

Model registry, tensor descriptions, provider selection, inference requests, synchronization and profiling.

Runtime owns model/provider sessions; tensor buffers have explicit ownership and asynchronous completion lifetimes.

## Dependency contract

Allowed direct dependencies: core, diagnostics, task-core.

No mandatory RHI or QHWI dependency. Optional neural-rhi-interop is a separate target; CPU fallback stays standalone.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/neural-runtime/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: NEURAL-001, NEURAL-002. Acceptance: CPU inference runs without graphics; provider fallback works; timings include transfers and synchronization.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
