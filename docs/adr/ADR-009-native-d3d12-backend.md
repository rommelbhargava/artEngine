# ADR-009 — Native D3D12 backend for the Windows first-frame path

## Status

Accepted 2026-10-15 for the initial Windows implementation. This supersedes ADR-004's provisional QHWI selection.

## Context

QHWI-002 failed its adoption gate: its D3D12 configuration unconditionally acquired Agility SDK and PIX content through upstream FetchContent, and its normal build required unpinned local DXC tooling. That conflicts with the project’s offline, explicitly pinned dependency policy. No QHWI source or generated output was adopted.

The immediate product goal is a verifiable first presented frame on the supported Windows/MSVC development environment. The public `art::rhi` contract remains backend-neutral and must not expose native Direct3D types.

## Decision

Implement `integrations/d3d12` as the first concrete adapter using the Windows SDK’s `d3d12`, DXGI and DXGUID import libraries. It is a Windows-only composition dependency, not a public RHI dependency and not a redistributed third-party archive. The adapter owns native devices, queues, resources, fences and presentation objects; public identity, validation and lifetime semantics remain defined by `art::rhi`.

The initial implementation sequence is deliberately narrow:

1. device/adapter selection, graphics queue, fence and error reporting;
2. RHI buffer upload/readback and deferred retirement validation;
3. extend RHI with a presentation-surface and clear-frame contract without leaking `HWND`, DXGI or D3D12 types;
4. ship a minimal Windows viewer that creates, clears, presents, resizes and tears down a surface;
5. add shader/pipeline/draw support only when the render-graph and renderer tickets need it.

Direct3D Agility, PIX, DXC and shader toolchains are excluded from this baseline. Any later use requires a separate dependency-manifest entry, provenance, redistribution decision and validation record.

## Consequences

The first backend is Windows/D3D12-specific, while task, asset, scene, command and public RHI consumers stay portable. Linux/Vulkan support remains a later explicit backend decision. QHWI remains documented only as an unsuccessful evaluated candidate; `integrations/qhwi` gains no build target.

The native adapter must prove its hardware matrix before its results can satisfy M2: device identity and driver, buffer round trip, queue ordering/fences, resource retirement, clear/present, resize and teardown. A successful compile does not count as GPU validation.
