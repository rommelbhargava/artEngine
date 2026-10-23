# Shared depth and ambient occlusion

REN-003 now exposes Off, SSAO and **Intel XeGTAO** through QHWI and Slang.
The former custom GTAO kernel has been removed. The restored production path
uses a shared depth prepass and one logical AO texture consumed by PBR.

```text
Current production graph: Depth prepass -> AO generation -> PBR scene.
XeGTAO performs its upstream prefilter, horizon and denoise work inside the AO
generation stage. When enabled, temporal reprojection follows the spatial result
inside the same logical AO generation stage.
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

The renderer exposes a backend-neutral history invalidation contract covering first
use, mode/radius/strength changes, scene revisions, large camera travel and camera
turns. The GPU reprojection pass is opt-in through `ART_AO_TEMPORAL=1`; the default
keeps the spatial result for a deterministic comparison. Both paths use a fixed
upstream XeGTAO noise index, and reset history from the current shared depth when
the contract reports invalidation.

`ambient-occlusion` is the single final R32Float visibility texture. Off and zero
strength produce exactly 1. PBR multiplies this with material AO on indirect/IBL
illumination; direct lighting, emissive and unlit materials retain their behavior.
The AO-only view displays this final texture.

Screen-space AO still cannot see hidden/off-screen geometry. XeGTAO's source
explicitly documents residual slope darkening. Our isolated oblique plane reaches
0.913726 visibility using the untouched kernel, including when tested with an
exact plane normal. The regression therefore limits XeGTAO slope bias to 10%,
while retaining the stricter 0.99 neutrality check for SSAO (32 boundary pixels
allowed). This is not a claim of equivalence to ray-traced ground truth.

## Controls

Dear ImGui **Ambient occlusion** provides method, radius, strength and shaded/
AO/depth views.

```powershell
$env:ART_AO='gtao'                 # off, ssao, gtao; default gtao
$env:ART_AO_TEMPORAL='1'           # enable history reprojection; default off
$env:ART_AO_RADIUS='0.06'          # normalized scene units, 0.001 through 0.3
$env:ART_AO_STRENGTH='1'           # 0 through 3
$env:ART_AO_DEBUG='ao'             # ao/depth; remove for normal shading
$env:ART_VIEWER_DURATION_MS='0'
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe
```

GPU scene timing includes depth, AO, PBR and overlay; cluster and shadow timings
are added for the displayed total.

## Verification (2026-10-22)

The Release W7800 fixture passes the four-mode GPU check: Off and zero-strength
are exactly neutral, SSAO and XeGTAO both occlude the corner fixture, and their
outputs differ in 33 pixels. Shared linear depth reports 75,432 populated
samples with nearest depth 0.416651. A separate viewer run with `ART_AO=gtao`
and deterministic 90/180-degree camera turns completes successfully at 4,236
FPS without the previous camera-rotation crash. The full Release suite passes
100/100 tests.

With `ART_AO_TEMPORAL=1`, the QHWI viewer completes the deterministic 90/180-degree
camera-turn regression at 5,116 FPS on the W7800. The four-mode W7800 readback
still passes with temporal enabled: Off and zero-strength remain neutral, SSAO and
XeGTAO occlude the fixture, and their outputs differ in 33 pixels. Screen-space AO
cannot see hidden/off-screen geometry, and XeGTAO retains its documented slope
bias. These are the remaining visual limits; temporal invalidation and camera-turn
stability are covered by the contract and GPU regression.

