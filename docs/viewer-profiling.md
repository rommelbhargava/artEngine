# Viewer profiling

The viewer includes Dear ImGui v1.91.9b and Tracy v0.11.1. The overlay renders
through a private QHWI renderer with Slang shaders. Only the ImGui Win32 platform
backend is used; there is no ImGui D3D12 renderer dependency.

## Launch

Build and run from the repository in PowerShell:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer -- /m:2
$env:ART_SCENE_PATH = 'D:\git\engine\assets\sponza\glTF\Sponza.gltf'
$env:ART_VIEWER_DURATION_MS = '600000'
& .\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe
```

The panel opens automatically. It shows FPS, frame history, CPU command recording,
frame-fence waiting, the CPU Present call, GPU rendering, scene counts, and
geometry/texture payload estimates. Payload estimates are not driver-reported VRAM
usage. GPU timings use QHWI timestamp queries around the scene and overlay,
read after the corresponding frame fence completes, up to two frames later.
They exclude texture import, presentation waiting and work outside that interval.

FPS and frame history remain available without a Tracy connection. CPU scopes,
plots and GPU zones are captured when a Tracy client connects. The viewer publishes
frame marks, frame/record/fence/present/GPU plots, and QHWI CPU/GPU instrumentation.
A large fence wait can reflect frame pacing; compare it with GPU render time
before diagnosing expensive drawing.

## Tracy capture

Use the matching [Tracy v0.11.1 tools](https://github.com/wolfpld/tracy/releases/tag/v0.11.1).
The locally downloaded tools are under out/tools/tracy-0.11.1.
In tracy-profiler.exe, connect manually to 127.0.0.1:8086.
Profiling is on demand, localhost only, with broadcast and system tracing disabled.

For a bounded capture, start the viewer and run:

```powershell
& .\out\tools\tracy-0.11.1\tracy-capture.exe -a 127.0.0.1 -o out/profiles/viewer.tracy -s 8 -f
& .\out\tools\tracy-0.11.1\tracy-csvexport.exe out/profiles/viewer.tracy
```

Capture files are local artifacts under ignored out/profiles, not committed assets.
The downloaded Windows tools archive has SHA-256
e01e73903dd8babb634cb9ae48f3d5b52f3b519cf895548dd06538190554dc8a.

## Dependencies and configuration

Source revisions, archive hashes and license paths are recorded in
[the manifest](../dependencies/manifest.json) and
[third-party notices](../THIRD_PARTY_NOTICES.md).
Source archives are retained in third_party/packages for offline configuration.
External headers remain private to integrations/qhwi. Generic tasks, assets and
RHI public contracts do not acquire ImGui or Tracy dependencies.

ART_ENABLE_VIEWER_UI and ART_ENABLE_TRACY default to ON for the QHWI integration.
They independently control overlay and instrumentation compilation.
Two missing semicolons in vendored QHWI profiling macros were fixed locally so
the enabled Tracy path compiles.

## Verification

Debug and Release viewer builds passed. Dependency policy checks passed, including
offline source archives and the pinned ImGui maintenance-version suffix.

A Release Sponza test with the graphics debug layer and a connected Tracy client
presented 45 frames, resized twice, received valid GPU timestamps and exited zero.
Its trace, out/profiles/imgui-sponza-resize.tracy, contains 48 frame events and
16,651 zones (capture includes initialization). An earlier eight-second trace
contains 285 frames and 97,169 zones. These prove capture operation, not a
reproducible benchmark baseline.

A native 3840x2054, 15-second Release run with the graphics debug layer presented
828 frames, averaging 55.11 FPS. The overlay was visually checked over textured
Sponza. A final eight-second native Release run without the graphics debug layer presented 479 frames at 59.59 FPS and exited zero with valid GPU samples. Performance varies with camera, instrumentation and frame pacing.

Run the bounded resize regression with ART_VIEWER_RESIZE_TEST=1 and the Sponza
scene. It resizes at frames 15 and 30, checks the final dimensions and exits after
45 presented frames. Resize releases retained command lists and reclaims queue
resources before replacing swapchain buffers.

See [directional lighting](viewer-lighting.md) for shadow pass timing and optional GPU frame readback.

Formal benchmark percentiles and runtime composition remain
open in the backlog.
