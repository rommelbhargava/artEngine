# Shared graph recording on QHWI

`GraphExecutor::Record` now records compiled passes into an already-recording RHI
command list. It supports typed buffer and texture bindings, imported initial
states and synchronous pass callbacks. `Execute` supports both buffer-only and
buffer-plus-texture allocation/submission APIs and delegates barrier recording to
this implementation.

## Ownership and failure contract

The graph executor validates all declared bindings and pass ordering before
emitting the first barrier or invoking callbacks. Missing resources in later
passes therefore fail without partially recording earlier passes. Structural
checks reject duplicate/unknown resources, invalid handle shapes, type/state
mismatches, invalid dependencies, repeated resource uses and overlapping logical
lifetimes mapped to one physical handle. Backend liveness remains checked by the
command-list implementation. Disjoint compatible buffer aliases preserve their
physical state across logical lifetime boundaries.

Barriers precede each pass callback. Repeated writes still produce an ordering
barrier when the abstract state remains ShaderWrite; repeated read-only accesses
in the same state avoid redundant barriers. Backend or callback failures stop
recording and return the original error with pass context. A failed recording may
contain partial commands and must be abandoned. Record never begins, ends,
resets, submits or waits for the caller's list. It does not roll back commands.
Callers externally synchronize their command list and physical resource lifetime;
callbacks and resource bindings are borrowed only during the synchronous call.

## Viewer integration

`renderer::RecordLightingPlan` owns the meanings of lighting resources and passes.
The app's `LightingGraph.hpp` translates renderer requests to the adapter's neutral
pass enum. The renderer does not include the adapter, and QHWI does not include or
link renderer/render-graph modules. Architecture rules remain unchanged.

The QHWI adapter exposes a short-lived RHI command-list view over the actual frame
list. Its typed handles use a unique domain per view, so foreign or previous-frame
handles cannot resolve. QHWI retains native resource state tracking across frames;
the bridge translates requested RHI after-states into QHWI states, rather than
assuming native resources begin Undefined every frame. Consecutive same-state
buffer UAV writes emit a QHWI global ordering barrier. The current sampled-texture
bridge serves the pixel-stage lighting path; compute storage texture support is
not implied by this integration.

The normal viewer now records cluster assignment, directional shadows and PBR scene
callbacks through the shared executor. Cluster write/read and shadow depth/sample
transitions are derived from graph declarations. The old feature-local transitions
run only in the diagnostic comparison path (`ART_GRAPH_EXECUTOR=0`). The city
launcher and validation scripts explicitly enable the shared executor. The normal
exit log reports the number of recorded frames, and Tracy includes a Shared graph
recording CPU zone. No graphics SDK type appears in the public recording callback.

The camera basis remains root-constant pass data. The graph's Uniform resource is
now accurately named `lighting-constants`: it binds the actual per-frame b3 buffer,
containing local-light and cluster settings. It is read by assignment and shading.
After resize, color/depth handles bind the newly current native textures.

The adapter still owns the two in-flight frame slots, fence waits, submission and
presentation. List/constants allocation and retirement now use shared ownership;
see [lighting resources](lighting-resource-ownership.md). QHWI automatic resource
tracking remains active inside pass commands. Startup uploads, visibility upload,
readback diagnostics and the swapchain presentation boundary are not yet a complete
shared allocation/execution graph. This work does not complete MEM-001 or RG-002.
The bounded lighting allocation/retirement step is complete. The remaining
MEM-001/RG-002 scope covers other resource classes and complete frame/device
lifecycle integration; it does not defer LIGHT-003 IBL.

## Validation

```powershell
cmake --build out/build/windows-gltf-qhwi --config Debug --target art_viewer art_local_lighting_gpu_check art_graph_recording_check art_clustered_lighting_check -- /m:2
.\out\build\windows-gltf-qhwi\libs\render-graph\Debug\art_graph_recording_check.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-ClusteredLighting.ps1 -Configuration Debug
```

Use Release in both commands for Release verification. CPU recording checks are
standalone (also registered in headless CTest when BUILD_TESTING is on). Real-device
fixtures are explicitly invoked and excluded from headless runs. GPU artifacts
remain under `out/captures/clusters-Debug` and `clusters-Release`.

Recorded evidence on AMD Radeon PRO W7800 / QHWI D3D12:

- Debug/Release builds pass module/header architecture checks unchanged.
- 53 recording checks pass: mixed buffer/texture barrier and callback order,
  imported initial state, no lifecycle ownership, preflight failures without
  command emission, backend/pass failure propagation, same-state write hazards,
  disjoint alias state continuity and detection of a third overlapping alias.
- Existing executor/allocation/submission tests pass 36 assertions in four cases;
  existing memory budget/retirement tests pass 19 assertions in three cases.
- Existing cluster reference checks pass 40,031 checks in both configurations.
- Ten clustered/baseline GPU pairs pass in Debug and Release with graphics
  debugging enabled, identical scene pixels and no console graphics warnings/errors.
  The verifier now additionally requires a positive shared-executor frame count,
  preventing a passing comparison from silently using the legacy path.

- Direct legacy/shared recording comparisons pass for spot, 64-light overflow and
  sparse 64-light fixtures in both configurations, covering 1,188,000 identical
  scene pixels per pair. Run `scripts/Test-GraphRecording.ps1 -Configuration Debug`
  (or Release); logs/captures go under `out/captures/graph-Debug` or `graph-Release`.
- Original six-mode local-light contribution checks still pass in Release.
- Debug Sponza records 45 frames through the shared executor while passing shadow
  depth readback, sun rotation, disable/re-enable and two resizes. Coverage is
  2,090,497 shadow samples, with 2,798,680 changed after rotation and zero invalid.
- The full 747-part city records 141 frames, renders at locked 1920x1080 with
  shadows/clustering, exits zero and has no console graphics warnings/errors.
  Its 1,188,000 scene pixels outside the overlay match the saved pre-executor city
  capture exactly. The GPU capture was visually inspected. This correctness smoke
  run, with GPU debugging enabled, is not a controlled performance benchmark.
