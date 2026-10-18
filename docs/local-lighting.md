# Point and spot lighting — LIGHT-001

This is a bounded forward-lighting baseline, implemented through QHWI and Slang.
It evaluates up to 64 local lights per shaded pixel. The full-list traversal remains the comparison baseline for the optional
[GPU clustered path](clustered-lighting.md).

## Ownership and data

The renderer's LocalLighting.hpp owns point/spot descriptions, validation,
normalization and packing. The app composition root translates the packed values
to the adapter's backend-neutral transport. The adapter does not include renderer
headers or own authoritative scene lighting. No graphics SDK types cross the
public boundary. QHWI owns GPU buffers, descriptors and draw commands.

Each light occupies four float4 vectors: position/range, linear RGB/intensity,
normalized emission direction/cosOuter, cosInner/spotFlag/minDistanceSquared/pad.
The GPU buffer is immutable for a preview session; gain and per-type enables use
frame constants. Future scene edits will require renderer snapshot synchronization
and resource retirement rather than mutating in-flight storage.

## Shading contract

Sun, point and spot lights use the same GGX/correlated-Smith/Schlick BRDF. Local
light intensity falls as 1 / distanceSquared, clamped by a positive minimum
source distance to keep the source finite. A squared range window approaches zero
smoothly at the cutoff. Spot emission uses the direction from the source toward
the surface; smoothstep blends between authored inner and outer cone cosines.
Angles are half-angles in radians with 0 <= inner < outer < pi/2.

To map source coordinates, packing applies (position - origin) * unitsPerWorld,
scales ranges/minimum distances by unitsPerWorld, and scales intensity by
unitsPerWorld squared. This preserves inverse-square illumination after scene
normalization. RGB intensity is relative and linear; exposure is not a calibrated
photometric camera. Invalid/nonfinite inputs, degenerate spot directions, collapsed
cone intervals, unrepresentable normalization and more than 64 lights are rejected.

Local contributions are added in linear space before the existing tone mapper and
sRGB encoding. Unlit materials bypass local lighting. Material AO applies to the
ambient approximation, not direct point/spot illumination. Local lights currently
have no visibility/shadow test and can therefore illuminate through walls.

## Preview controls

The viewer supplies an explicit warm point light and cool spot light for Sponza
and the supplied Downtown West preset. These are demonstration fixtures, not lights
imported from glTF or automatically discovered in street lamps. Their positions
are tied to the preview normalization/preset and are unsuitable for arbitrary
scenes. The ImGui Local lights section exposes Point lights, Spot lights and gain;
scroll the performance panel if necessary. ART_LOCAL_LIGHTS=0 disables both types.
The city launcher accepts -NoLocalLights and restores caller environment settings.
Tracy records total PBR GPU time plus local-light count and gain plots; no separate
local-light GPU pass exists in this forward baseline.

## Validation

```powershell
cmake --build out/build/windows-gltf-qhwi --config Debug --target art_viewer art_local_lighting_check art_local_lighting_gpu_check -- /m:2
.\out\build\windows-gltf-qhwi\engine\renderer\Debug\art_local_lighting_check.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-LocalLighting.ps1 -Configuration Debug
```

Use Release in both commands for the corresponding build. The script requires
Python 3, with no extra packages, and a real Windows/QHWI D3D12 graphics device.
It preserves the caller's environment and saves local logs/captures under out/captures.
It is intentionally excluded from headless CTest; CPU checks carry headless/unit labels.

The CPU suite checks inverse-square ratios, range/cone endpoints, finite source
behavior, normalization invariance, direction normalization, invalid values and
the 64-light limit. The GPU fixture isolates a red point source and blue spot
source over a white surface and compares actual readback pixels. A source outside
its range, a spot pointing away, and an explicitly disabled populated list must
match the no-local-light scene exactly outside the ImGui panel.

Recorded validation on AMD Radeon PRO W7800 / QHWI D3D12:

- Debug and Release builds pass, with 30 CPU behavioral checks each.
- All six GPU fixture modes pass in both configurations with graphics debugging
  enabled and no console validation warnings/errors. Center RGB changes from
  (158,158,158) to (170,158,158) for point and (158,158,170) for spot; range/cone/
  disabled outputs match the baseline scene exactly outside the overlay.
- A Debug Sponza run passes shadow depth readback (2,090,497 covered pixels,
  2,798,680 changed after sun rotation, zero invalid depths), toggle and two resizes.
- The complete 747-part city rendered with two preview lights at locked 1920x1080
  and exited zero. Its captured frame was visually inspected. The short four-second
  smoke run reported 52.02 FPS, but concurrent verification work means this is not
  a controlled performance comparison or a PERF-001 benchmark.

## Follow-up work

Shared graph integration for cluster assignment, authored glTF punctual-light import and scene/command editing,
local-light shadow maps or rays, IBL, cascades, LTC and dynamic GI remain separate
work. The full lighting backlog and dependencies are in TASKS.md. Completing this
bounded baseline does not mark REN-002 or the renderer/runtime milestones done.
