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
.\scripts\Run-DowntownWest.ps1
```

The launcher sets the street-level camera, a suitable fly speed, 1920x1080 client
size, directional shadows and uncapped presentation. It runs until the window
closes and restores the caller's environment afterward. Options include
-NoShadows, -VSync, -Width 2560 -Height 1440, -DurationMs 10000 and -ScenePath.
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
| Submitted triangles including instances | 8,185,249 |
| Uploaded material textures | 476 |
| Receiver / caster descriptor sets | 184 / 175 |

The overlay distinguishes unique geometry from the submitted instanced workload.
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
9.72 ms. This is the current all-instances baseline, not an optimized city renderer.

Importer regression tests pass (60 assertions / 5 cases), covering active-scene
selection, nested instances, repeated names, unlit and emissive strength. The
standalone viewer_scene_check covers multiple files, exact geometry sharing,
base offsets, inverse-transpose normals and exclusion of unlit sky bounds.

## Remaining work

This path is synchronous prototype viewer assembly. Asynchronous loading, scene
streaming, LOD, frustum/occlusion culling, per-instance transparent sorting and
renderer-owned reusable packet derivation remain open. Every active instance is
currently submitted. The scene is much larger than Sponza and its FPS should not
be compared with the 1,924 FPS uncapped Sponza smoke result as equivalent workloads.
Point/spot lights, clustered lighting, cascaded shadows and environment IBL remain
separate backlog work.
