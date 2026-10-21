# Shared depth prepass and ambient occlusion

REN-003 provides selectable Off/SSAO/GTAO through QHWI and Slang. The viewer graph is:

```text
Cluster assignment ---------------------------------> PBR scene
Directional shadows --------------------------------> PBR scene
Depth prepass -> Ambient occlusion ------------------> PBR scene
       |--------------------------------------------> PBR scene
```

The renderer declares ordering and access. The QHWI adapter owns the native
textures, descriptor sets, submission and fences. No renderer dependency is added
to the adapter. These are GPU passes, independent of the generic CPU task system.

## Depth contract

`viewer-depth` is a D32 hardware attachment. Opaque and alpha-masked geometry
populate it in the prepass; alpha-blended geometry does not occlude. The color
pass loads this attachment, uses LessEqual testing and disables depth writes.
Alpha masking uses the same texture, vertex alpha, material cutoff, visible
instance indices and camera transform as the color pass.

`scene-linear-depth` is sampled R32Float, written by the same prepass. Each texel
stores positive camera-space Z in normalized scene units. Background is exactly
the camera far plane, 20; it is not projected Z or `SV_Position.z/w`. Pixel centers,
top-left UV origin, camera aspect and the existing perspective projection define
position reconstruction. Consumers can import this resource without drawing
another camera prepass. Hardware depth remains an attachment and is not sampled.

The previous failed experiment used a lighting descriptor set containing the
prepass output itself. The working prepass uses minimal alpha/instance bindings.
The earlier claim that the crash proved an AMD sampled-D32 defect was unverified;
the existing shadow path already samples D32 successfully.

## One AO output

`ambient-occlusion` is a full-resolution R32Float sampled/storage texture. A QHWI
8x8 compute dispatch writes every pixel each frame. Off and zero strength write
exactly 1. SSAO evaluates a deterministic 24-tap cosine-weighted hemisphere.
GTAO searches both horizons in four view-aligned slices and integrates their
cosine-weighted visibility. Both reconstruct geometric normals from the shared
depth, choosing adjacent samples with smaller depth changes at discontinuities.
The GTAO approach follows the slice/horizon formulation described by
[Jimenez et al.](https://www.activision.com/cdn/research/Practical_Real_Time_Strategies_for_Accurate_Indirect_Occlusion_NEW%20VERSION_COLOR.pdf)
and illustrated by [Intel's XeGTAO](https://github.com/GameTechDev/XeGTAO).
This is artEngine's baseline kernel, not the full XeGTAO pipeline.

PBR multiplies screen AO with material AO for indirect/environment illumination.
Direct lights and emissive terms retain their existing contribution. Unlit
materials bypass lighting. The AO-only view displays the screen-space term.
No temporal history or depth mip chain is used, so changing modes needs neither
history invalidation nor graph recompilation. The same output stays bound.
Temporal filtering, denoising, downsampling and hierarchical sampling remain
future quality/performance work. Screen edges and missing off-screen geometry
retain the usual screen-space limitations.

Camera b0 uses a fence-protected per-frame upload buffer to keep the PBR root
signature below D3D12's 64-DWORD limit while retaining clustered light lists.
Depth/AO recreation drains submitted frames, replaces textures and updates both
frame slots' descriptors. R32Float color/sample/storage support is checked at
startup; unsupported devices fail with an explicit diagnostic.

## Controls

In Dear ImGui, open **Ambient occlusion**. **AO method** switches Off/SSAO/GTAO;
**AO display** selects Shaded, AO only, or Linear depth. Radius is in normalized
scene units; strength can be set to zero for an exact neutral baseline.

```powershell
$env:ART_AO='gtao'                 # off, ssao, gtao; default ssao
$env:ART_AO_RADIUS='0.06'          # 0.001 through 0.3
$env:ART_AO_STRENGTH='1'           # 0 through 3
$env:ART_AO_DEBUG='ao'             # ao or depth; unset for normal shading
$env:ART_VIEWER_DURATION_MS='0'    # keep viewer running
.\out\build\windows-gltf-qhwi\apps\viewer\Debug\art_viewer.exe
```

The GPU scene metric includes depth, AO, scene and overlay. Cluster and shadow
times are added to that interval for the displayed GPU total.

## Verification

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-AmbientOcclusion.ps1
```

The script builds an explicit GPU fixture and rejects D3D12 warnings/errors. The
fixture contains three intersecting walls and requires no external assets. In a
single process it switches Off -> SSAO -> GTAO -> zero strength, reads back the
actual AO textures and checks finite [0,1] visibility, exact neutral output,
contact occlusion, distinct kernels and valid populated linear depth. Readbacks
wait for GPU completion and restore sampled state after each copy.

W7800 Debug validation: Off/zero strength were exactly 1; SSAO occluded 11,883
pixels; GTAO occluded 10,294; the kernels differed at 11,889 pixels. Linear depth
covered 75,432 surface pixels with nearest Z 1.30169. The repeat run had no
D3D12 validation warnings. The graph prepass/consumer dependency checks and two
viewer resizes also passed. Sponza interior captures demonstrated visible contact
occlusion for both modes.

The same GPU checks passed in Release with identical fixture readback results.
The existing point/spot lighting image regression passed, including exact neutral
range/cone/disabled cases after the camera CBV change. The complete existing
83-test engine suite passed. Its local test cache initially lacked MSVC `/EHsc`;
restoring the standard exception flags fixed the unrelated Catch2 failure probe.
