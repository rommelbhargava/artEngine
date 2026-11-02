# Mesh LOD and current-frame occlusion

PERF-004 adds two independently switchable optimizations to the QHWI viewer.

- `ART_MESH_LOD=0` disables LOD; default is 1. `ART_LOD_PIXELS` sets the projected simplification error target (default 1 pixel).
- `ART_OCCLUSION_CULL=0` disables GPU occlusion; default is 1 when the shared depth prepass is active.

Meshoptimizer 1.3 generates up to two reduced index ranges per unique primitive, targeting half and quarter triangle counts with attribute-aware simplification and locked boundaries. Original vertices, normals, colors and UVs are shared. Masked/blended materials and imported sky geometry retain full detail. A conservative batch choice uses the nearest visible instance bound and largest affine scale; depth and PBR use exactly the same chosen range. Original indices remain available to shadows and BLAS. This is discrete per-batch LOD, not meshlet/continuous LOD or streaming; distributed instances in a batch can limit reductions. Simplification adds startup work and index memory.

Occlusion runs inside the scene pass after the current frame's depth prepass. Slang first max-reduces linear depth into 16x16-pixel tiles, then tests eight-corner instance AABBs against all overlapping tiles, with pixel/depth guards. Background holes, invalid bounds and near-plane crossings retain visibility. Each batch uses a 64-thread group and stable compaction; QHWI indirect arguments set its PBR instance count. Transparent ordering is retained. No previous-frame visibility, CPU/GPU mid-frame wait, native graphics API bypass or occluder AABB rasterization is used.

The depth prepass still draws all frustum-visible opaque/masked geometry; only subsequent PBR instances are occlusion-culled. Shadows and ray acceleration structures are unaffected. Two fence-protected argument/metadata/readback slots protect reuse. Bounds refresh after object edits; resize rebuilds depth-tile bindings after the existing idle barrier. Logs expose GPU occlusion cost and kept/candidate instances. These resources are adapter-owned native subpass resources, with the scene graph's existing shared-depth read dependency; they are not yet a general render-graph visibility service.

Validation:

- `art.mesh_lod_check`: actual reduction, original-index preservation, alpha preservation, shared primitive reuse, projected selection and disabled reference.
- `scripts/Test-Visibility.ps1`: hidden-object fixture actually culls; four cardinal views match disabled-occlusion captures exactly.
- `scripts/Test-RayTracing.ps1`: existing alpha, fog, reflection, fallback, resize and editing GPU checks.
- `scripts/Test-DowntownPerformance.ps1`: 360 identical camera angles through one full turn, GPU validation, per-task timings, and a captured frame. Use `-NoLod` and/or `-NoOcclusion` for reference runs. The benchmark uses 640x360 with GPU debug enabled; timings are diagnostics, not shipping 1080p performance.

Source provenance and MIT notices: [meshoptimizer](../third_party/meshoptimizer/README.artEngine.md), [manifest](../dependencies/manifest.json). Algorithm documentation: https://github.com/zeux/meshoptimizer/tree/9e1f07b159d3cb777f1c67ed31fc11fd117986f4#simplification

## Validated Downtown result

The final wave-prefix implementation completed 360 fixed-angle frames on the W7800 with GPU validation and no warnings/errors: `out/captures/visibility-wave-city.log`. It retained 8,805,022 / 13,026,895 tested instances (32.4% rejected), averaged 1.327 ms of GPU visibility work, and saved 289,574 LOD triangles per frame. Whole-frame GPU averaged 23.00 ms versus 23.86 ms with both disabled; PBR averaged 3.25 versus 5.13 ms. Throughput was 22.13 versus 21.19 FPS. CPU recording remained the dominant limit (43.86 ms versus 45.89 ms). These debug-enabled diagnostic samples are single runs, not statistical performance guarantees.

The captured same-angle city frame differs from the full-detail reference by under 0.006 average 8-bit levels per RGB channel. All four occlusion-only fixture views match exactly; 19 ray/fog/resize/edit GPU cases and 16 focused CTests pass. An earlier serial compaction attempt cost 19 ms and was replaced before commit.

## CPU draw preparation (PERF-005)

`ART_DRAW_PREP=0` restores the previous preparation/recording path; default is 1. Static opaque/transparent classification is retained once, visible opaque queues are reused for depth and PBR, and only visible transparent draws need sorting. Opaque order and the 256-depth/128-PBR draw limits per native pass are preserved. Even an empty opaque queue records a depth clear, preventing stale depth.

Pipeline and material descriptor bindings are reused within each native pass and reset at every encoder boundary or pipeline change. Material constants, instance offsets, selection and AO modes still update per draw. Cascade selection skips noncasters before testing instance bounds and reuses scratch storage. LOD affine scales are cached until edits, and meshes with no reduced LOD skip distance preparation. Logs report preparation time and issued/requested bindings. `scripts/Test-DowntownPerformance.ps1 -NoDrawPrep` provides the reference path.

### CPU-stage validation and limits

Seven focused CTests, four exact occlusion/reference views and 19 ray/fog/resize/edit GPU cases pass. Downtown completes 360 fixed camera angles with zero GPU validation warnings/errors. Back-to-back logs `out/captures/draw-preparation-reference.log` and `draw-preparation-final.log` show preparation falling from 0.445 to 0.190 ms and issued bindings falling from 4,999,994 to 2,470,200 (50.6% fewer). The saved LOD triangle count and GPU retained-instance totals match exactly across paths.

Overall throughput did **not** improve in this sample: reference 19.70 FPS / 49.17 ms CPU recording, optimized 18.70 FPS / 51.53 ms. GPU averages also varied from 23.93 to 25.25 ms, with unrelated recording scopes varying upward. An earlier optimized run encountered anomalous GPU load and is not used as speedup evidence. These measurements establish lower preparation/binding work and clean rendering, not an end-to-end FPS win. Remaining work is to profile native command encoding/material draws under an isolated repeatable load; this change does not implement parallel recording or material-indirect multi-draw.
