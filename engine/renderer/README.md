# renderer

Status: REN-001 in progress. Layer: 5. Target: `art_renderer`.

## Purpose and ownership

Render-scene synchronization and composable PBR, depth, lighting, shadow, AO and tone-mapping features.

Renderer owns render-scene caches and feature instances; infrastructure is injected and owned by runtime.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command.

No MCP, editor or QHWI; use graph synchronization and logical feature outputs. Optional animation/neural interfaces require explicit links.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/renderer/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: REN-001, REN-002, REN-003. Acceptance: glTF PBR scene renders; AO Off/SSAO/GTAO switch without restart; logical outputs remain valid.

`RenderScene` owns validated draw-ready positions, normals, indices and aggregate bounds.
`UpdateGeometry` accepts the authoritative scene revision and skips rebuilding when
the revision is unchanged; `art_render_scene_check` covers cache invalidation.
`Visibility.hpp` adds renderer-owned bounds batches, frustum rejection and stable
visible-ID ranges so applications can derive visibility without importing a backend.
`MaterialCache.hpp` validates the complete PBR scalar/texture contract and skips
rebuilding unchanged source revisions, keeping material identity independent of
glTF and QHWI types.
It accepts plain CPU arrays, so glTF importers can feed it without leaking importer or
backend types across the renderer boundary. The QHWI viewer currently uses these normals
for fixed directional Slang lighting; GPU resource ownership, material binding, camera
controls and PBR passes remain REN-001 work.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

## Directional lighting

The viewer now has world-space sun controls, filtered directional shadows and
per-pass Tracy timing. See [lighting implementation and verification](../../docs/viewer-lighting.md).
REN-002 remains open for broader reusable integration; LIGHT-003 IBL and LIGHT-004 cascades are delivered below.

Point/spot descriptions and normalized packing are in `LocalLighting.hpp`; see
[local lighting contract](../../docs/local-lighting.md). QHWI transport is composed
by the viewer app, preserving the renderer/adapter dependency boundary.

`ClusteredLighting.hpp` owns the cluster grid, storage budget, reference cell bounds
and graph resource/pass declarations. The viewer composes the neutral QHWI compute
path; see [clustered lighting](../../docs/clustered-lighting.md) for validation,
controls and the remaining RG-002 executor integration.

`LightingExecution.hpp` maps renderer lighting declarations to typed physical
resources and shared graph recording. Applications supply pass recorders; no
QHWI/adapter type enters the renderer API. See [recording](../../docs/graph-recording.md).

`LightingResources` realizes two graph frame slots and their constant buffers under
shared memory budgets. See [ownership and validation](../../docs/lighting-resource-ownership.md).

`Environment.hpp` owns API-independent linear RGBE loading and startup diffuse/GGX/BRDF baking. The viewer composes the resulting images with the QHWI adapter. See [HDR environment IBL](../../docs/environment-ibl.md).

`CascadedShadows.hpp` owns API-independent stable split fitting and overlap. See [cascaded shadows](../../docs/cascaded-shadows.md) for caster selection, cache contracts and validation.

`Ltc.hpp` exposes immutable GGX fit tables and the CPU rectangle reference evaluator; `LocalLighting.hpp` packs validated one-sided rectangular emitters alongside point/spot lights. See [LTC area lights](../../docs/ltc-area-lights.md) for table provenance, material/range contracts and validation limits.

## Ambient occlusion

`AmbientOcclusion.hpp` defines the backend-neutral Off/SSAO/GTAO contract. The
viewer uses a shared hardware/linear depth prepass, then one QHWI compute AO pass
and one sampled visibility texture for PBR. Modes switch without restart or
history. See [shared depth and AO](../../docs/shared-depth-and-ao.md) for controls,
resource lifetime, algorithm limits and real-device verification.
