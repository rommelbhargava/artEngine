# qhwi-adapter

Status: QHWI-001 assessment and the recorded-hardware QHWI-002 gate complete. Layer: adapter. Target: `art_qhwi_adapter`.

`art_viewer --capabilities report.json` and ImGui's GPU capabilities panel expose
native feature/format support and the executed integer-Gather probe separately
from implemented renderer features. See [capability validation](../../docs/qhwi-capabilities.md),
including the local QHWI format-query corrections.

## Purpose and ownership

QHWI initialization, backend selection, native translation, submission, synchronization, capability probing and the Windows glTF preview path.

Adapter owns native objects implementing RHI resources; explicit completion drives destruction.

## Dependency contract

Allowed direct dependencies: core, rhi; pinned external QHWI.

No renderer, scene or MCP. Only this target exposes QHWI privately. The vendored dependency identity and retained runtime packages are recorded in the QHWI adoption evidence.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/qhwi-adapter/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Current delivery

QHWI-001 and the recorded-hardware QHWI-002 gate are complete. The [assessment](../../docs/qhwi-assessment.md) records Qualcomm's candidate source, revision/license, build-policy conflict and capability plan. The wrapper is an in-tree D3D12-only integration: it extracts retained runtime packages locally, disables upstream downloads and keeps QHWI private to this target.

The adapter creates a device and queue, validates a deterministic upload/readback operation, compiles Slang shaders, creates a Win32 swapchain, uploads glTF vertex/index buffers and draws indexed geometry with a depth attachment. See the [gate result](../../docs/qhwi-adoption-gate.md) and [Sponza preview guide](../../docs/sponza-preview.md).

QHWI is the required production backend. The direct D3D12 prototype is not a production path. QHWI integration starts by constructing an artEngine-owned offline wrapper around the assessed source, then validating device, resource, submission and presentation behavior on recorded hardware.

The viewer runs device and upload/readback preflight before presentation, reporting imported primitive, vertex and index counts. The viewer now has a fly camera and a five-map Slang PBR material path, with WIC image decoding and color-correct mipmaps private to this integration. Broader hardware-matrix capture remains platform-expansion work; render-graph execution is tracked by RG-002.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

## Viewer instrumentation

The private Dear ImGui renderer uses QHWI command lists and Slang shaders.
Tracy CPU/GPU instrumentation is on demand and restricted to localhost.
Dependency source archives are pinned and retained for offline builds.
See [viewer profiling](../../docs/viewer-profiling.md) for metrics and validation.

## Directional lighting

The viewer now has world-space sun controls, filtered directional shadows and
per-pass Tracy timing. See [lighting implementation and verification](../../docs/viewer-lighting.md).
REN-002 remains open for cascades, point/spot lights and environment lighting.

## Multipart glTF scenes

The complete Downtown West directory can now be loaded with retained node
instances and shared geometry/material resources. See
[city launch and validation](../../docs/downtownwest.md).

## Shared depth and AO

The QHWI/Slang viewer records a minimal opaque/masked depth prepass, producing
hardware depth plus sampled linear view depth. A compute pass writes the common
Off/SSAO/GTAO visibility texture consumed by PBR. Dear ImGui switches modes and
shows AO/depth debug views. See [contracts and verification](../../docs/shared-depth-and-ao.md).
