# Shared depth and ambient occlusion

REN-003 defines Off, SSAO and **Intel XeGTAO** through QHWI and Slang.
The former custom GTAO kernel has been removed, but the production viewer
currently selects the safe Off fallback while the reverted shared-depth
integration is repaired.

```text
Target graph: Depth prepass -> AO generation -> Spatial denoise -> AO temporal -> PBR scene.
Current production graph: directional shadow -> PBR scene with material occlusion.
      |-------------------------------------------------------> PBR scene
Cluster assignment / directional shadows / environment --------> PBR scene
```

The renderer declares pass ordering and access. The QHWI adapter owns native
resources, descriptors, submission and fences; it has no renderer dependency.
These are GPU passes, separate from the reusable CPU task system.

## Shared depth

The prepass writes D32 hardware depth and sampled R32Float positive camera-space
Z, with background exactly 20. Opaque and alpha-masked geometry participate;
blended geometry does not occlude. Alpha masking and camera/instance transforms
match the color pass. PBR loads the hardware attachment, tests LessEqual and
disables depth writes. Effects reuse `scene-linear-depth` without drawing another
camera prepass. Pixel centers, top-left UVs, aspect and vertical tan(FOV/2)=0.75
are shared by all reconstruction and reprojection paths.

## Original XeGTAO implementation

The MIT-licensed [Intel source](https://github.com/GameTechDev/XeGTAO/tree/a5b1686c7ea37788eeb3576b5be47f7c03db532c)
is pinned at `a5b1686c7ea37788eeb3576b5be47f7c03db532c` under
`third_party/xegtao`. Both original headers remain byte-identical to upstream.
Configure-time SHA256 validation detects modifications. No upstream media,
application framework, or competing graphics backend is required.

Private Slang entry points call the original functions:

1. Encode shared Z as `-1/Z`. Setting upstream DepthUnpackConsts to `{1,0}`
   makes its own linearizer recover Z, avoiding a lossy near/far depth round trip.
2. `XeGTAO_PrefilterDepths16x16` produces the original five-level R32Float pyramid.
3. `XeGTAO_MainPass` runs high quality: three slices, three steps per side.
   `XE_GTAO_GENERATE_NORMALS_INPLACE` selects Intel's depth-normal reconstruction.
4. Two original `XeGTAO_Denoise` passes use packed visibility and R8 edges.
   Only the final pass applies Intel's visibility scale. Resolve converts the
   packed result to the shared floating-point spatial AO output.

`GTAOUpdateConstants` supplies the original constants. Full precision and FP32
depth are selected through upstream macros. The only compatibility macros supply
Vanilla's saturate alias and zero thin-object heuristic. Original Hilbert/R2
noise uses a fixed temporal index of zero, as recommended without TAA. No
custom horizon integral, slice weighting, or replacement XeGTAO denoiser remains.

SSAO remains a separate 32-tap cosine-hemisphere implementation with its own
edge-aware spatial filter. Neither path silently substitutes for XeGTAO.

## Camera stability

A separate **artEngine temporal pass**, downstream of Intel's spatial denoiser,
reconstructs world positions and projects them into the previous camera. History
stores visibility, positive Z and an octahedral world normal. Bilinear taps must
pass depth/normal rejection; local surface-aware neighborhood clamping limits
stale shadows. Accepted history blends at 85%. The pair of history images follows
submission order, independently of the two CPU frame slots.

First use, resize, camera cuts, mode/radius/strength changes, object edits and
history disable/re-enable invalidate history. Scene revisions conservatively
invalidate the entire history. A reset outputs current spatial visibility exactly.
Resize drains GPU work before replacing textures and both descriptor slots;
constants remain protected by each frame's fence.

`ambient-occlusion` is the single final R32Float visibility texture. Off and zero
strength produce exactly 1. PBR multiplies this with material AO on indirect/IBL
illumination; direct lighting, emissive and unlit materials retain their behavior.
The AO-only view displays this final texture, including stabilization.

Screen-space AO still cannot see hidden/off-screen geometry. XeGTAO's source
explicitly documents residual slope darkening. Our isolated oblique plane reaches
0.913726 visibility using the untouched kernel, including when tested with an
exact plane normal. The regression therefore limits XeGTAO slope bias to 10%,
while retaining the stricter 0.99 neutrality check for SSAO (32 boundary pixels
allowed). This is not a claim of equivalence to ray-traced ground truth.

## Controls

Dear ImGui **Ambient occlusion** provides method, radius, strength, shaded/AO/depth
views, and **AO history stabilization** (enabled by default).

```powershell
$env:ART_AO='gtao'                 # off, ssao, gtao; default gtao
$env:ART_AO_TEMPORAL='1'           # 0 compares spatial-only output
$env:ART_AO_RADIUS='0.06'          # normalized scene units, 0.001 through 0.3
$env:ART_AO_STRENGTH='1'           # 0 through 3
$env:ART_AO_DEBUG='ao'             # ao/depth; remove for normal shading
$env:ART_VIEWER_DURATION_MS='0'
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe
```

GPU scene timing includes depth, AO, PBR and overlay; cluster and shadow timings
are added for the displayed total.

## Verification (2026-10-21)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-AmbientOcclusion.ps1 -Configuration Debug
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-AmbientOcclusion.ps1 -Configuration Release
```

The script rejects D3D12 warnings/errors. Both configurations passed on W7800:

- Corner fixture: exact neutral Off/zero-strength, 16,248 SSAO and 14,370 XeGTAO
  pixels below 0.99; distinct outputs at 16,773 pixels; 75,432 populated Z samples.
- Oblique plane: three SSAO boundary pixels below 0.99; XeGTAO minimum 0.913726,
  with no pixels below 0.9. This explicitly records upstream approximation bias.
- Camera flight combines translation, yaw and pitch. Visibility is compared at
  reprojected world points, rejecting disoccluded samples. Across 18,439 samples,
  spatial mean absolute variation was 0.0151954 and stabilized variation 0.00430511,
  a 71.7% reduction. The test requires at least a 15% reduction.
- Seven history-reset readbacks verify first use, camera cut, radius, strength,
  temporal disable/re-enable and object movement. Reset output matches current
  spatial AO exactly, preventing stale history from surviving those transitions.

The Sponza shared-graph flight run also passed: 937,717 reprojected samples,
spatial MAE 0.0528451 versus stabilized MAE 0.0383123 (27.5% less variation),
with all seven resets verified. Normally shaded Sponza rendering and two viewer
resizes (960x540 then 800x360, with ImGui/Tracy) passed without D3D12 warnings.
The fixture percentage is not a promise of the same improvement on every scene.

The complete 83-test headless engine suite passed after graph integration.
Dependency tests also reject changed/missing vendored files and unpinned revisions.
REN-003 remains **Review** pending acceptance of scene appearance. Numerical
stability checks establish improvement, not elimination of every screen-space
artifact. Earlier custom-GTAO screenshots and metrics are superseded by these
upstream implementation results.
