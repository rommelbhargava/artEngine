# Downtown performance audit — 2026-10-31

Measured on W7800 / QHWI D3D12, Release, 640x360, 15-second camera spin, GPU validation disabled, UI hidden, hardware shadows/reflections/fog, SSAO and sky enabled. 285 frames / 15.0783 seconds = 18.90 FPS (52.91 ms/frame). This is a moving-camera diagnostic, not a fixed-path benchmark. Raw output: out/captures/perf-audit-city.log.

## CPU recording averages

| Work | ms/frame |
|---|---:|
| Cluster assignment recording | 0.0077 |
| Four-cascade caster selection | 7.9326 |
| Shadow draw recording | 11.8370 |
| Depth prepass recording | 2.8472 |
| SSAO recording | 0.0047 |
| Ray lighting recording | 0.3165 |
| PBR, fog/sky and UI recording | 2.9443 |
| Total recording, inclusive | 27.7484 |

Caster selection plus shadow recording consume 71.2% of recording time. Visibility/camera/setup/uploads and other unscoped recording account for the remainder. These CPU values do not measure GPU execution. PBR/fog/sky remain grouped; separate native GPU pass timing is still required.

Final-frame observations (not averages): main frustum culling 1.5789 ms, fence wait 22.1485 ms, presentation 0.0564 ms; cluster GPU 0.0044 ms; surface ray GPU 2.8337 ms. Do not sum final-frame samples with averages. CPU and GPU overlap.

## GPU measurement defect

QHWI D3dCommandList::beginTimerQuery schedules a timer for a native pass. endProfilingPass writes its end timestamp and clears m_scheduledTimerQuery. The viewer wraps multiple native shadow/scene passes with one timer, so shadow=10.7694 ms and scene=0.23416 ms in this run cover only their first native pass. The displayed summed GPU=13.8417 ms is incomplete. Depth, SSAO, remaining shadow/PBR batches and fog/sky need individual queries aggregated after the frame fence. The one-compute-pass cluster and ray timers have the correct scope.

## Ranked improvements

1. Correct GPU timings first: timestamp every native pass, aggregate per logical task and report mean/p95 alongside CPU recording and wait times. Add separate depth, AO, fog, sky and submission scopes. Avoid presenting the current sum as full-frame GPU time.
2. Cull unused cascades when RT consumers are active. renderShadow and caster selection currently test global shadows, irrespective of RT selection. Determine whether any raster consumer remains (alpha-blended materials, atlas fog fallback, diagnostics); skip only when none need the atlas. This is the largest obvious redundancy, but removing all cascades unconditionally breaks transparent/fallback shading.
3. Fix ineffective shadow caster selection: 139,655,171 of 140,159,580 candidates retained (99.64%); 285 atlas updates, zero cache hits. Use a spatial hierarchy, tighter conservative caster volumes, per-cascade dirty caching and a static/dynamic caster split. Preserve offscreen casters and test camera movement.
4. Reduce draw recording: thousands of material batches are traversed for each cascade, depth and PBR. Build reusable opaque packets, group compatible state, then evaluate indirect multi-draw/GPU visibility. Preserve the native pass batching limits introduced to fix earlier crashes.
5. Remove redundant RT primary rays: ray_lighting.slang uses depth only to reject background, then traces a camera ray to recover the surface again. Supply normals/material IDs or a compact surface buffer from rasterization and reconstruct position from depth. Measure added bandwidth against saved rays; depth alone cannot recover all material data.
6. Reduce scene geometry cost: final frame still submitted 11.61 million triangles for 8,261 visible instances. Add LOD, hierarchical visibility and conservative HZB occlusion. Treat GPU ray geometry LOD separately to avoid reflected-object popping.
7. Partition opaque and transparent draws once. Current renderScene computes all draw depths and stable-sorts all batches every frame even though only alpha-blended draws require depth ordering. Sort only visible transparent work; retain state-friendly opaque order.
8. Optimize the prepass carefully: it reuses the full PBR shader interface for driver stability. A dedicated minimal depth/alpha shader can reduce work, but must retain the proven binding/vertex contract and pass Downtown rotation regressions. Keep shared depth for AO, fog and future visibility.
9. Reflection quality/performance: evaluate half-resolution rays, roughness-dependent sampling and temporal/spatial denoising. Current full-resolution primary traversal plus four reflection samples and secondary sun rays are costly. These need correct full GPU measurements and disocclusion tests.
10. Volume work: retain stride-2 visibility sampling; evaluate half-resolution/froxel scattering with depth-aware reconstruction and shared visibility/history. Split sky and fog timing before deciding their priority. Keep leaf alpha and thin-volume regressions.
11. Avoid neutral-work dispatches: AO Off still dispatches a white-output compute pass; disabled RT clears its output every frame. Consider persistent neutral textures or initialize on mode/resize transitions, respecting in-flight frame slots. Low priority compared with cascades.
12. Editing/loading: TLAS rebuilds drain the queue and instance edits upload the entire instance buffer. Dirty-range uploads and refit/update can reduce edit stalls. These are not the steady camera-spin bottleneck: camera movement does not rebuild TLAS.

The debug-enabled prior run was 8.75 FPS; this validation-disabled run is 18.90 FPS. Different frame sampling/camera trajectories prevent treating their ratio as an isolated debug-layer benchmark. Performance remains poor without validation, so turning validation off is not the complete fix.

Update: the GPU scope defect and consumer-based cascade scheduling are now fixed; see [measured results](gpu-profiling.md). The timing figures above describe the earlier audit build.
