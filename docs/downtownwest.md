# Downtown West multipart viewer

The viewer accepts a glTF file or a directory of glTF/GLB parts through
ART_SCENE_PATH. The supplied scene is:
D:\git\thirdlife\gltf\downtownwest_complete\parts

All 747 parts are loaded in deterministic path order. No scene subset or proxy
replaces the supplied geometry. Source files are read without modification and
are not added to this repository.

## Launch

From the repository in PowerShell:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer -- /m:2
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

The launcher sets the street-level camera, a suitable fly speed, 1920x1080 client
size, directional shadows and uncapped presentation. It runs until the window
closes and restores the caller's environment afterward. Options include
-NoShadows, -NoCulling, -NoLocalLights, -VSync, -Width 2560 -Height 1440, -DurationMs 10000 and -ScenePath.
Loading progress is printed per ten parts and shown in the window during material
preparation. The exported sky and terrain remain in the scene.

ART_VIEWER_DURATION_MS=0 now means run until closed. ART_VIEWER_MOVE_SPEED sets
normalized scene units per second. Other camera controls retain their mappings.
R restores the configured street-level pose. The launcher's camera coordinates are a tested preset for this supplied export;
other multipart scenes may need a different pose.

## Import and rendering

ImportInstancedFile retains mesh-local geometry and every mesh node reachable
from the selected glTF scene, including nested transforms. It does not duplicate
geometry for each instance. ImportFile remains the existing flattened preview
contract. Source/kind/index-qualified asset identities handle legal repeated
authored names. Unlit and emissive-strength material extensions are preserved.

The viewer composition helper shares geometry only after exact packed-vertex and
rebased-index comparison. Hashes identify candidates but never establish equality.
The GPU uses 48-byte vertices and 96-byte affine/inverse-transpose instance data.
Material factors are draw constants. Draws explicitly pass the instance-buffer
base as integer bits in constants; they do not depend on API differences in
SV_InstanceID base-offset semantics. See the
[Microsoft HLSL command-information specification](https://microsoft.github.io/hlsl-specs/proposals/0015-extended-command-info/).

Textures are shared by exact compressed-file bytes and interpretation (sRGB,
linear or normal). Identical texture bindings share descriptor sets. This avoids
exhausting QHWI's fixed shader-visible sampler heap with one set per city batch.
All graphics commands and instance data use QHWI; shaders remain Slang.

Lit geometry defines common framing bounds. Unlit backgrounds remain rendered,
but a large sky sphere cannot dominate camera scale or cast scene shadows.
Instance normal matrices account for nonuniform scales. Groups containing
reflections currently use two-sided rasterization; exact per-instance mirrored
winding grouping remains future work.

## Workload and validation

The complete supplied export assembles into:

| Item | Count |
|---|---:|
| glTF parts | 747 |
| Primitive instances | 122,968 |
| Draw batches | 5,542 |
| Exact unique geometry primitives | 579 |
| Unique vertices | 7,608,693 |
| Unique triangles | 4,059,647 |
| Main-pass triangles before visibility reduction | 81,852,469 |
| Uploaded material textures | 476 |
| Receiver / caster descriptor sets | 368 (two frame slots) / 175 |

The overlay distinguishes unique geometry from the submitted instanced workload.
The previous 8,185,249 submitted-triangle documentation count was a transcription
error; the measured full instance workload is 81,852,469 main-pass triangles.
Geometry/instance payload is about 406 MiB and material texture mip payload about
799 MiB; these are not driver-reported residency or total allocation sizes.

The full city was rendered, captured and exited zero. A street-level Release
smoke run averaged 58.63 FPS across 10.08 seconds, with the final viewport
3840x2054, shadows disabled and graphics debugging disabled. The window changed
size during the run, so this is not a fixed-resolution benchmark. A captured
1920x1080 street frame was visually inspected. Earlier malformed placement was
caught in frame inspection and corrected before acceptance.

A full shadow-enabled graphics-debug run also exited zero: 232 frames in
10.109 seconds (22.95 FPS), final viewport 3840x2054, last shadow GPU sample
13.0 ms. These measurements include all instances without visibility reduction.

The production launcher completed a fixed 1920x1080, five-second shadow-enabled
run at 40.03 FPS (202 frames / 5.04664 seconds), with no graphics debug layer.
It exited zero. Last sample: CPU record 8.66 ms, GPU render 22.56 ms, shadow
9.72 ms. This is an earlier all-instances baseline, before visibility reduction.

Importer regression tests pass (60 assertions / 5 cases), covering active-scene
selection, nested instances, repeated names, unlit and emissive strength. The
standalone viewer_scene_check covers multiple files, exact geometry sharing,
base offsets, inverse-transpose normals and exclusion of unlit sky bounds.

## Camera visibility

Conservative per-instance AABBs are derived once from indexed mesh-local positions
and transformed using the absolute affine matrix, including reflected and
nonuniform scales. Each frame tests those world bounds against the same six
planes used by the Slang camera projection. Touching/intersecting boxes remain
visible. Invalid bounds fail open. This is CPU frustum culling, not occlusion
culling or GPU-driven dispatch.

Visible instance IDs are compacted in stable batch order. The scene pass uploads
only IDs into one of two fence-protected QHWI buffers and skips empty batches;
geometry and transforms remain resident. Material descriptors are shared per
texture binding and frame slot. The shadow pass uses a separate static identity
list and retains offscreen casters. Camera visibility therefore cannot remove a
shadow that should reach the visible scene.

The ImGui Frustum culling checkbox toggles the feature live. ART_FRUSTUM_CULLING=0
or launcher -NoCulling restores all instances. The overlay and Tracy report
visible instances, nonempty batches, submitted main-pass triangles and CPU culling
time. Shadow submissions are separate from that triangle counter.
ART_VIEWER_LOCK_CAMERA=1 disables camera movement for reproducible diagnostic
captures. ART_VIEWER_LOCK_VIEWPORT=1 removes resize/maximize controls for fixed
client-size comparisons. The normal launcher clears both diagnostic settings so
fly controls and resizing remain active.

The standalone art_qhwi_frustum_check runs 20,048 checks, including all six planes,
intersections, rotated cameras, aspect changes, transformed bounds, an independent
clip-space oracle and stable compaction with overlapping source indices.

A paired Release run on the AMD Radeon PRO W7800 used the street preset above,
locked camera and 1920x1080 client size, VSync off, shadows on and graphics debug
off. Import/material preparation is excluded; each sample includes one frame
readback. These are short smoke measurements, not the percentile benchmark required
by PERF-001.

| Camera culling | Frames / seconds | FPS | Main instances | Nonempty batches | Main triangles |
|---|---|---:|---:|---:|---:|
| Off | 306 / 8.04835 | 38.02 | 122,968 | 5,542 | 81,852,469 |
| On | 436 / 8.03398 | 54.27 | 72,869 | 1,417 | 39,225,187 |

This is a 42.7% throughput improvement for this pose. Last culling sample: 1.845 ms
CPU. Last total GPU sample dropped from 24.98 to 17.52 ms, while the shadow sample
remained about 9.6-9.9 ms. Individual samples are not averages. Offscreen shadow
work remains a substantial bottleneck.

Both runs exited zero and reported the same final camera and resolution. The two
GPU captures were compared outside the overlay (x >= 820): all 1,188,000 scene
pixels match exactly, with zero channel difference. The captured frame was also
visually inspected. An explicit Debug graphics-layer Sponza regression passed
directional-shadow readback, rotation/toggle, two resizes and shutdown with culling
enabled. Local logs and captures are under out/captures/city-fixed-{off,on}.*;
these machine-specific artifacts are intentionally not tracked.

## Remaining work

This path is synchronous prototype viewer assembly. Asynchronous loading, scene
streaming, LOD, occlusion culling, per-instance transparent sorting and
renderer-owned reusable packet derivation remain open. Shadow caster culling and hierarchical visibility acceleration also
remain open. The scene is much larger than Sponza and its FPS should not
be compared with the 1,924 FPS uncapped Sponza smoke result as equivalent workloads.
Point/spot preview fixtures are now available; see [local lighting](local-lighting.md).
Authored light import, clustered lighting, local shadows, cascaded sun shadows and
environment IBL remain separate backlog work. The historical culling comparison
above predates local lights; it is not a benchmark of the updated lighting path.

The launcher enables GPU clustered local lighting by default. Use `-NoClusters`
or the ImGui Local lights checkbox to compare the full-list baseline. See
[clustered lighting](clustered-lighting.md) for correctness checks and timing limits.

## Optional hardware rays

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1 -RayTracing -NoSavedSettings
```

This enables hardware sun shadows, one-bounce GGX scene reflections and ray
visibility for fog. `-NoSavedSettings` makes the launch reproducible; omit it
to use the scene's saved controls. The ImGui Hardware ray tracing panel reports
capability, fallback and surface ray GPU cost. The AS build has a separate
2048 MiB default budget; textures and raster geometry require additional memory.
See [ray lighting](ray-tracing.md) for limitations and automated rotation tests.


## Standalone dtw_water file

The importer accepts shared material UV mappings from alternate TEXCOORD sets and bakes KHR_texture_transform scale, rotation and offset into the preview UV stream (including extension texCoord overrides). Texture slots that require different mappings still fail explicitly because the preview has one UV stream. External images remain required. Reference: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_texture_transform

Validated assets/dtw_water/Demo_Environment.gltf: 9 draws, 36 textures, rendered overview, no GPU validation errors; all six importer tests pass. Source asset unchanged. Logs/capture: out/captures/dtw-water-overview.log and dtw-water-overview.png. Use ART_VIEWER_CAMERA=0,0.6,1,0,-30 for an overview and ART_SCENE_SETTINGS=0 to bypass a previously saved camera.
