# Compute tree wind

The instanced multipart viewer animates the seven explicitly registered Downtown
West tree meshes: oak A, pine A/B/C, and narrowleaf A/B/C. The inventory identified
129 mesh nodes in 43 files. This is an explicit asset registry, not a substring
classifier; tree-shaped lamps and street lights stay static. Source assets are
neither modified nor uploaded.

All material primitives of a tree share its minimum local Y and full height.
A Slang compute pass bends XZ quadratically with height, keeping roots fixed.
It updates normals analytically using the deformation Jacobian and always reads
an immutable rest buffer. Disabling wind restores original positions and normals
exactly. Instances of a mesh share phase and tree-local wind direction.
Independent instance motion, world-aligned direction across rotated instances,
branch rigs and leaf flutter are future work. The flattened single-file preview
is not animated.

## Controls

Open **Atmosphere > Tree wind**: enable, pause, strength (maximum tip displacement
as a fraction of height, up to 0.08), speed, and tree-local direction. Controls
persist in the scene sidecar under `wind`; runtime counts are not serialized.
Pause freezes the current pose. Disable restores the rest pose. Phase restarts
on scene load; it is not a saved simulation checkpoint.

Startup defaults: `ART_TREE_WIND`, `ART_WIND_STRENGTH`, `ART_WIND_SPEED`, and
`ART_WIND_DIRECTION`. Saved settings take precedence. `ART_WIND_TIME` is a
deterministic testing override in phase units. Default strength is 0.025.

## Rendering and cost

The compute pass runs before depth, shadow, and material passes on the QHWI
queue. They share the deformed vertex buffer. Conservative culling bounds include
the maximum bend. Changing tree geometry invalidates cached cascades. Ray tracing
selectively rebuilds tree BLAS and then TLAS after deformation, so shadows,
reflections, and fog rays use the same geometry. Barriers order writes, builds,
and readers. The **Wind + AS** performance segment includes compute and builds.

QHWI's current D3D12 update implementation leaves the source AS unset, so the
feature uses full builds for affected BLAS, rather than an invalid refit.
This is costly for the city's 4,334,131 unique animated vertices. Rest records
cost 48 bytes each (about 198 MiB here), plus retained AS build buffers. Existing
ray budget estimates include the retained build buffers; wind rest memory is
separate adapter-owned memory. Shared meshes are deformed once, not per instance.

## Verification

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer art_tree_wind_gpu_check art_scene_settings_check art_viewer_scene_check
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_tree_wind_gpu_check.exe
ctest --test-dir out/build/windows-gltf-qhwi -C Release -R "art.(viewer_scene_check|scene_settings_check)" --output-on-failure
python tests/tree_wind_render_check.py
python tests/tree_wind_city_check.py
```

GPU readback verifies fixed roots, moving upper vertices, unchanged static
geometry and material attributes, analytic normals, and exact rest restoration.
Image tests isolate moving ray shadows on a diffuse floor and reflections on a
mirror floor. Selection and settings round-trip tests pass. The city test copies
settings to `out/captures/tree-wind-city/` and checks a full rotation with all
three ray effects enabled. It covers the two-dimensional dispatch required above
4,194,240 tree vertices.

The 2026-11-13 W7800/D3D12 city run completed 546 frames over 20.31 seconds and
27.42 radians of camera rotation with clean GPU validation. Wind + AS averaged
12.09 ms. The viewport changed during that run, so this is diagnostic timing,
not a controlled-resolution performance comparison. Current test scripts lock
the viewport to reduce that variability.

Final locked-viewport run: 574 frames in 20.049 seconds at 640x360, 28.63 FPS;
Wind + AS averaged 12.03 ms and whole-frame GPU time 29.53 ms. Camera yaw
advanced 28.06 radians. All three ray features stayed active and validation was
clean. These measurements include the debug layer. Raster shadow verification
also passed (288 changed floor pixels), alongside 221 ray-shadow and 1,398
reflection pixels in the generated fixture. The GPU readback test now crosses
the two-dimensional dispatch row boundary explicitly.
