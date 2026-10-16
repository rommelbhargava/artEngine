# qhwi-adapter

Status: QHWI-001 assessment complete; QHWI-002 gated implementation. Layer: adapter. Proposed target: `art_qhwi_adapter`.

## Purpose and ownership

QHWI initialization, backend selection, native translation, submission, synchronization and capability probing.

Adapter owns native objects implementing RHI resources; explicit completion drives destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, rhi; pinned external QHWI.

No renderer, scene or MCP. Only this target exposes QHWI privately. No vendor identity/version is assumed yet.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/qhwi-adapter/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: QHWI-001, QHWI-002. The [assessment](../../docs/qhwi-assessment.md) records Qualcomm's candidate source, provisional revision/license, build-policy conflict and capability plan. QHWI is not yet fetched, selected as a dependency, or linked.

QHWI-002 begins only with hash-pinned offline archives and retained notices for QHWI, QRE and every retained transitive source. Its wrapper must disable every upstream fetch and optional feature not deliberately evaluated. Acceptance: resource round trips, command/fence correctness, offline shader pipeline, triangle presentation, resize and teardown pass on recorded Windows x64 D3D12 hardware. A failed required check blocks adoption and requires a superseding ADR; it cannot be worked around by exposing QHWI types from RHI.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
