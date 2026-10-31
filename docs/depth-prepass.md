# Hardware depth prepass

The viewer enables the prepass by default. Set `ART_DEPTH_PREPASS=0` to compare
against a single scene pass. Startup output reports the actual mode.

Opaque and masked draws populate D32 depth before scene shading. Blended draws
are excluded. The prepass uses the scene vertex/pixel shaders and root layout,
with color writes masked off. This preserves exactly the same instance mapping,
projection, culling, and alpha clipping as the color pass. The color attachment
is scratch at this point; the scene clears it afterward. The scene loads D32,
uses LessEqual depth testing, and does not write depth for opaque geometry.
This is a conservative compatibility path, not a minimal dedicated depth shader.
It does not yet expose sampled linear depth for AO.

Both scene and prepass recordings use bounded render-pass chunks, preserving
depth between chunks. This avoids depending on an unbounded deferred command
stream as camera visibility changes in large scenes.

For a repeatable camera regression, set `ART_VIEWER_SPIN_TEST=1` and launch
`scripts/Run-DowntownWest.ps1 -DurationMs 12000`. The test rotates through the
normal camera update at 1.4 radians/second, independently of keyboard focus.
Check exit status, nonzero recorded frames, and the final yaw (about 16.7 radians
from the default pose). A stationary smoke test does not cover this regression.

The separate depth shader variants reproduced an access violation in
`amdxc64.dll` on the W7800. The shared scene shader path passed the same
full-scene rotation with the prepass enabled. This isolates a triggering shader
configuration; it is not evidence of a general Slang compiler defect.

Validation on W7800/D3D12 at 1280x720: prepass ON, shadows ON, graph ON,
20 seconds, 400 frames, 400 shadow updates, final yaw 27.9172 radians
(over four complete turns), normal exit and all lighting allocations reclaimed.
This moving-camera stress case averaged 20 FPS; shadow rendering was about
11.5 ms in the final frame. Performance optimization remains separate work.
