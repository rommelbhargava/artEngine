# qhwi-adapter

Status: QHWI-001 assessment complete; QHWI-002 gate failed before adapter implementation. Layer: adapter. Proposed target: `art_qhwi_adapter`.

## Purpose and ownership

QHWI initialization, backend selection, native translation, submission, synchronization and capability probing.

Adapter owns native objects implementing RHI resources; explicit completion drives destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, rhi; pinned external QHWI.

No renderer, scene or MCP. Only this target exposes QHWI privately. No vendor identity/version is assumed yet.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/qhwi-adapter/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: QHWI-001, QHWI-002. The [assessment](../../docs/qhwi-assessment.md) records Qualcomm's candidate source, provisional revision/license, build-policy conflict and capability plan. QHWI is not yet fetched, selected as a dependency, or linked.

QHWI-002 began with a D3D12-only build assessment. It found that upstream unconditionally acquires D3D12/Agility and PIX packages through FetchContent, and that normal compilation requires generated shaders and an explicitly supplied DXC. This fails the current offline dependency policy before any adapter/hardware checks can begin. See the [gate result](../../docs/qhwi-adoption-gate.md).

QHWI is the required production backend. The direct D3D12 prototype is not a production path. QHWI integration starts by constructing an artEngine-owned offline wrapper around the assessed source, then validating device, resource, submission and presentation behavior on recorded hardware.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
