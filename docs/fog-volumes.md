# FOG-001 - Placeable ray-marched fog and sun shafts

Run the viewer normally, turn off **AO only**, and expand **Fog volumes** in
the performance panel. No fog is created until you add a box.

1. Face the location where fog should go. Set **Placement distance**, then click
   **Add fog cube ahead**. It creates a world-space box centered ahead of the
   camera, with visible opacity at that distance. It stays put when you move.
2. Select a **Fog box** in the list. Edit **Fog position**, **Fog size** (full
   dimensions), **Fog density**, and **Fog color**. The selected box has an amber
   wire outline; **Show fog bounds** hides it. Bounds are an editor overlay and
   are visible through scene geometry; edges crossing the near plane are omitted.
3. **Move fog ahead** repositions the selected box using the current camera and
   placement distance. **Delete fog box** removes it. Per-box and global enable
   switches let you compare the effect without deleting anything.

Up to three independent axis-aligned boxes are supported. Positions and sizes
use the viewer's normalized world units. For Downtown, start with placement
distance `0.01` and box size `0.01`. Creation chooses density inversely with the
placement distance. Fog controls are separate from glTF object selection, and
edits autosave with [per-scene settings](scene-settings.md). No source assets are modified.

## Rendering contract

All GPU work uses QHWI and offline Slang shaders. A fullscreen composition
subpass inside the graph's scene recording reads the shared positive-Z linear
depth, loads scene color, and blends fog before the ImGui overlay. No extra
scene draws, framebuffer readback, native D3D calls, or volume textures are
needed. The depth prepass is required; unavailable depth disables placement and
composition. AO-only debug bypasses fog so AO comparisons remain meaningful.

Each pixel reconstructs a world ray, clips box intersections against visible
opaque depth, and integrates homogeneous extinction using Beer-Lambert
transmittance. Ray segments are split at all box boundaries; overlapping boxes
sum extinction and mix their constant source colors, independent of list order.
It works from inside or outside a box. Surfaces in front block fog; geometry
inside a box receives only the segment before the surface. Background rays can
see fog even where there is no geometry. Depth comes from opaque/alpha-tested
geometry; alpha-blended transparent surfaces are not separate fog boundaries.

Within occupied intervals, a midpoint ray march integrates sun single scattering
and view transmittance. Sun visibility comes from the same four-cascade atlas,
split positions, tile-clamped bilinear PCF, and cascade blending as the surface
renderer. Each sample selects its cascade using its own view-space depth, not
the final surface depth. The Henyey-Greenstein phase function controls angular
scattering. Zero source illumination produces absorption without adding light.
No temporal jitter is used. Empty intervals are skipped, and thin boxes receive
at least one sample rather than disappearing between global march steps.

In **Fog volumes**, adjust **Fog march steps** (16-128, default 64), **Fog
ambient**, **Fog sunlight**, **Fog anisotropy**, and **Volumetric sun shadows**.
Positive anisotropy favors looking toward the sun. To see shafts, position a box
where geometry partially blocks sunlight; wholly sunlit or wholly shadowed fog
does not produce alternating beams. Keep the Directional lighting sun shadows
enabled. Switching only volumetric shadows off preserves surface shadows and
turns shadow-shaped shafts into unoccluded fog illumination.

Composition currently uses the viewer's display-space scene color; a full HDR
pre-tonemap composite remains future work. Fog color and sunlight gain are
appearance controls. Local-light scattering, medium attenuation toward the sun,
heterogeneous density/noise, multiple scattering and temporal filtering are not
implemented. Low march counts can show banding. This is full-resolution marching,
not a froxel performance implementation. Selected outlines are editor overlays.

The descriptors borrow shared depth and sun-atlas textures and are rebuilt after
fence/queue drain on resize. Two integration-owned 512-byte upload buffers hold
the boxes and sun/cascade data; a slot is mapped only after its frame fence.
These fixed 1 KiB of fog constants are not charged to the shared lighting-buffer
budget; broader MEM-001 resource integration remains open. Camera/viewport data
uses one 80-byte root update, below QHWI's 128-byte deferred packet maximum.
Scene GPU timing includes fog composition. No fog draw occurs without boxes.

## Reproducible startup

To seed one box ahead of the initial camera (optional):

```powershell
$env:ART_FOG="1"
$env:ART_FOG_DISTANCE="0.01"
$env:ART_FOG_SIZE="0.01"
$env:ART_FOG_DENSITY="150"
$env:ART_FOG_COLOR="0.65,0.75,0.85"
$env:ART_FOG_STEPS="64"
$env:ART_FOG_SUN_GAIN="2"
$env:ART_FOG_AMBIENT="0.08"
$env:ART_FOG_ANISOTROPY="0.3"
$env:ART_FOG_SUN_SHADOWS="1"
$env:ART_AO_DEBUG="0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

`ART_FOG=0` starts without boxes. The GUI controls still work. Density zero or
disabled boxes are neutral. For a normal shaded scene ensure `ART_AO_DEBUG=0`.
`ART_FOG_COUNT=1..3` seeds coincident boxes for reproducible overlap tests.

For a self-contained roof-slit demonstration, with one editable fog box already
placed, run from the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-FogDemo.ps1
```

It generates the small glTF fixture locally and runs indefinitely. Toggle
**Volumetric sun shadows** to compare shafts with uniform haze. Use RMB/WASD
to inspect the box from different positions; edits use the same placement UI.
This fixture is a visibility test, not a production art scene.

## Foundation validation

W7800 / QHWI D3D12 Release: all nine real-device fixtures exited cleanly with
graphics validation enabled. The visible box changed 57,600 of 230,400 pixels;
zero density, behind-camera, and fully opaque-occluded boxes exactly matched the
disabled image. Camera-inside fog remained visible. Three coincident boxes
matched one triple-density box within one output code value, and the center pixel
matched an independent Beer-Lambert reference within two code values. Two actual
resize/aspect changes passed. Eight focused CTests pass, including 14 slab checks.

At the foundation checkpoint, the deferred-encoder limit was enforced by splitting the 224-byte payload into
80/96/48-byte updates, each below QHWI's 128-byte maximum. This resolved the
overlap discrepancy found during validation. The subsequent sun-scattering work
is a separate checkpoint, using the two fenced upload buffers instead.

## Ray-march GPU checks

Run after building Release (Python standard library only):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-FogVolumes.ps1
```

The script generates a small glTF room with roof slits, renders neutral controls,
shadowed/unshadowed fog, 16/64/128-step quality levels and absorption-only fog.
It restores process environment settings on exit. Image checks require actual
volumetric shadow attenuation, agreement with independent Beer-Lambert and
Henyey-Greenstein single-scattering references, and convergence toward the
128-step image. On W7800/D3D12, 64-step mean error was 1.006 output code values,
versus 4.2244 at 16 steps. The roof-slit capture was visually inspected: a
diagonal light shaft becomes uniform haze when only volumetric shadows are off.
Graphics validation was enabled; all fixture runs exited cleanly. Resize and
unsupported-depth fallback are included. Output: `out/captures/fog-validation`.

Downtown regression with graphics validation enabled: 1280x720, 138 frames over
15.044 seconds, final yaw 18.8174 radians, SSAO and three seeded boxes enabled,
64 march steps and cascaded sun shadows. It exited zero with complete shared
lighting teardown and no reported graphics validation warnings/errors. The
validation run averaged 9.17 FPS; this is a correctness check with expensive
city shadow redraw and CPU validation, not a performance claim. Further fog
optimization (froxel/half-resolution lighting and filtering) remains separate.

## Fine foliage-shadow filtering (FOG-002)

Alpha-cutout leaves in the sun shadow atlas can create sharp leaf-shaped
occlusion in the fog. The fog shader never samples the leaf material's RGB map.
Visible geometry also remains visible through translucent fog; filtering does
not erase leaves or building textures on those surfaces.

**Fog shadow softness** now widens only volumetric shadow sampling. Default is
4 atlas texels; try 8-12 for a softer foliage pattern, or 0 for the original
bilinear comparisons. Nine Gaussian-weighted bilinear shadow comparisons remain
clamped within the selected cascade tile. Surface shadow sampling, scene color,
density and extinction are unchanged. This is a volume-lighting filter, not a
physical sun-size/penumbra solver. Nonzero softness costs more shadow reads.
Large occluders still produce god rays; softness cannot remove every legitimate
leaf/building silhouette while retaining all geometry-driven shafts.

**Fog debug view** distinguishes three cases (turn AO-only debug off first):

- **Composite**: the normal scene with fog and sky.
- **Scattering only**: fog illumination on black, without material color or sky.
- **Transmittance**: fog visibility/thickness in grayscale, without illumination.

Both controls autosave in per-scene JSON as `fog.shadow_softness` and
`fog.debug_view`. Startup overrides are `ART_FOG_SHADOW_SOFTNESS=0..24` and
`ART_FOG_DEBUG=0..2`.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-FogShadows.ps1
```

Nine W7800/D3D12 GPU fixtures pass with validation enabled. A generated
alpha-masked leaf canopy reproduces fine shadow patterns. Green and purple
material versions yield byte-identical scattering-only images, proving RGB is
not leaking into fog. At softness 12, interior image variation falls from
287947 to 106841 (about 63%); the default softness 4 gives 114419 (about 60%). Fog transmittance and the fog-disabled surface
images remain byte-identical, while shadow occlusion remains measurable. Sharp
and filtered captures were visually inspected. All 17 prior fog/god-ray fixtures
and 15 focused CTests also pass. Filtered 64/128-step mean error is 0.5935 output
code values, versus 3.6006 at 16 steps, on the roof-slit fixture.
All 21 sky GPU fixtures also pass after the shared shader change, including
foreground clipping, fog composition, cloud motion, resize and camera rotation.

### Ray-traced volume shadows

With ray-traced volume shadows enabled, positive softness uses four symmetric world-space visibility samples. Its width comes from fog box dimensions and march quality, not camera-ray intersection length. Zero retains one hard alpha-tested ray. The RT control is dimensionless and is now editable in the UI; atlas mode retains texel units. This reduces projected foliage detail at increased GPU cost without changing surface shadows or reflections. Residual mottling remains: this is an improvement, not closure of the reported visual defect.

The ray-tracing fixture checks that softness changes the image, reduces high-frequency shadow variation, preserves occlusion, and does not leak leaf texture RGB. The existing hard path remains covered at softness zero.


Verification: hard and softened 0/90/180/270-degree covariance captures pass;
independent analytic blocker tests pass; ray image regressions pass. The broader
9x9 reconstruction has maximum channel MAE 2.511/255 against the full-resolution
fixture (limit 5). A 20-second city spin completed 903 frames with clean D3D12
validation. At the actual constrained viewport 644x461, static fog/sky rose from
5.79 ms to 10.36 ms. These are debug-run observations, not native-resolution
performance claims. Full visual closure remains pending.
