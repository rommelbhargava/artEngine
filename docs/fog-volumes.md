# FOG-001 - Placeable fog boxes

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
edits last for this viewer session. No source assets are modified.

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

This is a bounded homogeneous colored-fog feature. It does not yet sample sun
or local lights, volumetric shadows, phase functions, noise, or multiple
scattering. Composition currently uses the viewer's display-space scene color;
HDR light transport and a pre-tonemap composite remain future work. Constant
source colors are appearance controls, not physically calibrated scattering.
World rays and depth clipping are volumetric rather than a translucent cube
surface. Selected outlines are drawn only by the editor overlay.

The descriptor borrows the shared depth texture and is rebuilt after fence/queue
drain on resize. Per-frame box data uses 224 bytes of root constants, keeping
the descriptor and constants within the existing QHWI root budget. Scene GPU
timing includes fog composition. No fog pass is drawn when there are no boxes.

## Reproducible startup

To seed one box ahead of the initial camera (optional):

```powershell
$env:ART_FOG="1"
$env:ART_FOG_DISTANCE="0.01"
$env:ART_FOG_SIZE="0.01"
$env:ART_FOG_DENSITY="150"
$env:ART_FOG_COLOR="0.65,0.75,0.85"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

`ART_FOG=0` starts without boxes. The GUI controls still work. Density zero or
disabled boxes are neutral. For a normal shaded scene ensure `ART_AO_DEBUG=0`.

## Foundation validation

W7800 / QHWI D3D12 Release: all nine real-device fixtures exited cleanly with
graphics validation enabled. The visible box changed 57,600 of 230,400 pixels;
zero density, behind-camera, and fully opaque-occluded boxes exactly matched the
disabled image. Camera-inside fog remained visible. Three coincident boxes
matched one triple-density box within one output code value, and the center pixel
matched an independent Beer-Lambert reference within two code values. Two actual
resize/aspect changes passed. Eight focused CTests pass, including 14 slab checks.

The deferred-encoder limit is enforced by splitting the 224-byte payload into
80/96/48-byte updates, each below QHWI's 128-byte maximum. This resolved the
overlap discrepancy found during validation. The subsequent sun-scattering work
is a separate checkpoint.
