# GPU profiling and cascade demand

The vendored QHWI D3D12 timer patch records timestamps at explicit beginTimerQuery/endTimerQuery boundaries. Previously its scheduled timer ended at the first native pass, undercounting multi-pass scene/shadow scopes. The patch supports independent nested scopes without changing the public QHWI API; it is an artEngine-local modification to the pinned source and must be retained/reviewed during upgrades.

The viewer uses two fence-protected query slots. Whole-frame timing encloses recorded GPU commands (not CPU recording or presentation). Depth, AO and fog/sky/UI have separate scopes. Existing shadow timing now includes all cascades; scene timing includes all PBR batches and composition. Logged PBR time subtracts nested composition; the displayed whole-frame GPU time comes from its own query, not an incomplete sum. Logs include averages and sample counts; the last two in-flight frames are excluded from aggregate samples. The image regression checks that non-overlapping child averages fit within the full-frame scope with small tolerance.

CPU task timings remain CPU recording costs. Do not add them to GPU times because execution can overlap. Fog and sky currently share one composition draw and are reported together.

## Cascade demand policy

The adapter checks the current visible receivers after culling. Cascades are required for lit receivers without active RT sun visibility, visible alpha-blended receivers (which still use atlas visibility), or active fog requiring atlas sun visibility. Global shadow disable removes demand. AO-only and transmittance-only views do not create ordinary shading demand. Shadow/cascade diagnostics explicitly retain the atlas. ART_FORCE_SHADOW_ATLAS=1 is a comparison override.

When no consumer needs it, the viewer skips cascade fitting, caster selection/upload and all atlas draws. The existing cache is retained; reactivation fits the current view and validates sun/caster revision before reuse. Moving/deleting objects and switching modes therefore cannot silently reuse an invalid atlas. Conservative retention for transparent materials is intentional.

## Downtown validation, 2026-10-31

W7800, Release, GPU validation enabled, 640x360, UI hidden, four reflection samples, RT sun/reflections/volume, SSAO and sky enabled. Both runs start at the same camera pose and spin for 15 seconds. This is a moving-view diagnostic; frame counts and exact sampled orientations differ, so the ratio is not a fixed-path benchmark.

| Measurement | Correct profiling, old scheduling | Consumer-based cascades |
|---|---:|---:|
| FPS | 7.94 | 18.79 |
| Whole-frame GPU average | 72.97 ms | 30.37 ms |
| Cascade GPU average | 56.10 ms | 17.89 ms |
| CPU recording average | 123.40 ms | 50.59 ms |
| Cascade updates / frames | 120 / 120 | 91 / 284 |
| Final yaw | 16.762 rad | 17.768 rad |

Both runs exit zero without GPU warnings/errors/live resources. The optimized run skips 193 frames' atlases, retaining them for visible transparent materials. Capture: out/captures/cascade-demand-city.png; logs: gpu-profile-city-baseline.log and cascade-demand-city.log in the same directory.

The optimized per-task GPU averages are: depth 3.062 ms, AO 0.043 ms, cluster 0.007 ms, rays 4.664 ms, PBR 3.656 ms and fog/sky/UI 0.937 ms, plus cascades above. Non-overlapping task averages fit inside the independently measured frame scope. Transparent directions still incur substantial cascade cost; eliminating that requires a supported shadow path for those receivers, not dropping their shadows.

Validation also covers exact image equality with forced/skipped unused atlases, visible transparent and fog fallback consumers, unavailable RT, live RT/raster switching, resize, moving casters, CPU regressions and the existing fog suite. See scripts/Test-RayTracing.ps1 and scripts/Test-FogVolumes.ps1. The local timer patch does not claim Vulkan validation.


## Receiver-aware cascade casters (PERF-003)

When hardware sun rays cover opaque surfaces, restrict raster casters to the light-space XY bounds of visible transparent receivers, with a four-texel PCF guard. Preserve the original projection, whole-scene light Z, and offscreen upstream casters. Raster fog, debug modes and raster fallback retain full cascade bounds. Receiver planes participate in the atlas cache key. `ART_SHADOW_RECEIVER_CULL=0` restores the reference selection.

Validation: focused frustum tests and 19 GPU ray cases pass, including exact transparent culling/reference image equality. Downtown GPU-debug rotation completed 472 frames, yaw 20.7781 radians, without validation warnings/errors. Shadow selections fell to 13,879,407 / 108,193,360 candidates; average shadow GPU cost was 4.326 ms and CPU shadow recording 5.750 ms. Throughput was 31.38 FPS at 640x360, versus the previous demand-only diagnostic 18.79 FPS / 17.893 ms shadow GPU. These timed spins sample different orientations and are diagnostics, not a deterministic benchmark. Logs: `out/captures/receiver-cull-city.log` and `receiver-cull-tests.log`.
