# d3d12 adapter

Status: Planned implementation under D3D12-001. Layer: Windows composition adapter. Proposed target: `art_d3d12_adapter`.

## Purpose

Privately implement the backend-neutral `art::rhi` contracts using the Windows SDK’s Direct3D 12 and DXGI APIs. The adapter owns native device, queue, fence, resource and presentation objects. It is the path to the first clear/presented frame.

## Boundary

Allowed direct dependencies: core, diagnostics, rhi, Windows SDK `d3d12`, `dxgi` and `dxguid` libraries. Public headers may not expose D3D12, DXGI, COM or window handles. No renderer, scene, command, MCP or QHWI dependency is permitted.

The adapter is Windows-only and is not configured on other platforms. It relies on the supported Windows SDK supplied by the toolchain; it downloads or redistributes no SDK component. Agility SDK, PIX and DXC remain out of scope until separately approved and pinned.

## Initial delivery

D3D12-001 adds device/queue/fence/resource conformance and records actual hardware evidence. D3D12-002 extends the RHI presentation contract and provides the first viewer clear frame, resize and clean teardown.

## References

- [ADR-009](../../docs/adr/ADR-009-native-d3d12-backend.md)
- [QHWI gate result](../../docs/qhwi-adoption-gate.md)
- [Backlog](../../TASKS.md)
