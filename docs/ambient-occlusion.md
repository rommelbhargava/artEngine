# Shared ambient occlusion / SSAO

In the performance overlay, expand **Ambient occlusion**. Select **SSAO** in
**AO method**, adjust **AO radius**, **AO strength**, and **AO bias**, and enable
**AO only** to inspect grayscale visibility. White means unoccluded. Changes
apply to the next recorded frame without a graph rebuild or temporal history.

Off is the default. It writes exactly 1 to the same `ambient-occlusion` R32Float
texture as SSAO. The graph records depth prepass -> ambient occlusion -> PBR
scene, with explicit color-write/sample and compute-write/sample transitions.
AO multiplies material AO for indirect ambient/IBL light only. Direct lights,
sunlight, and emissive contributions are not darkened by screen-space AO.

The SSAO baseline reconstructs positive-Z view positions from linear depth and
the viewer projection. Normals use the less discontinuous horizontal/vertical
depth derivatives, oriented toward the camera. Sixteen cosine-weighted hemisphere
samples are projected back into the depth image, with a radius range weight and
depth bias. Radius and bias are in the viewer's normalized scene units, not
source-asset meters. This is conventional hemisphere SSAO, not GTAO/XeGTAO.

This initial output is raw SSAO: it can be noisy, cannot account for off-screen
geometry, and has no temporal accumulation or bilateral denoiser. The AO-only
view is linear grayscale. GUI controls expose only implemented Off/SSAO modes.
`ART_AO=gtao` prints an explicit unsupported-method message and uses Off.
Disabling the depth prepass also falls back to neutral Off output.

Startup settings for reproducible comparisons:

- `ART_AO=ssao` (or `off`)
- `ART_AO_DEBUG=1` for AO only
- `ART_AO_RADIUS=0.03`, `ART_AO_STRENGTH=1`, `ART_AO_BIAS=0.0002`
- `ART_AO_SELF_TEST=1` switches Off -> SSAO -> Off and reads back actual GPU
  output at frames 5, 15, and 25. Use a camera that sees geometry and allow at
  least 30 frames. It requires white Off samples, nontrivial SSAO, and finite
  values within [0,1]. Combine with `ART_VIEWER_RESIZE_TEST=1` to test resizing.

Verified on W7800/D3D12:

- Same-camera Sponza captures: Off and strength zero are entirely white; SSAO
  debug contains [61,255] grayscale and visible contact/recess occlusion.
- Live Off/SSAO/Off GPU readback: occluded pixel counts 0 / 21631 / 0, with no
  invalid values, across two resizes and clean D3D12 validation.
- Downtown, 1280x720: 241 frames over 12 seconds, final yaw 16.6984 radians,
  depth prepass, SSAO, clusters and shadows enabled, clean exit.
- Seven focused lighting, graph, shadow and frustum checks pass.

GPU scene timestamps currently exclude the separate AO dispatch; they should
not be interpreted as total GPU frame cost. Overall frame throughput includes it.
Upstream XeGTAO integration remains the next REN-003 step.

## Downtown white-output correction

The original normal reconstruction rejected squared cross products below
`1e-14` in scene units. At Downtown's normalized scale and 1920x1080, valid
pixel derivatives fall below this threshold, so most surfaces returned white.
Derivatives are now scaled independently before taking their cross product;
the degeneracy check measures their angle rather than their scene-space area.
Sample rotation also uses a second hash step to remove long correlated streaks.

The Downtown launcher defaults to radius `0.0015` and bias `0.00002`, preserving
explicit environment overrides. The generic viewer defaults remain unchanged.
These distances depend on scene scale, so the larger generic radius is not a
suitable Downtown preset. AO still starts Off unless SSAO is selected.

Same-camera 1080p captures reproduced the nearly white output before the fix.
Excluding the UI-covered portion, only 1,241 of 1,188,000 pixels were below
250/255. With the normal fix at the same original radius, 1,085,919 were below
250/255. The final city preset and decorrelated sampling were visually inspected
in an overlay-free capture: contact occlusion is visible around curbs, benches,
planters and buildings (382,032 pixels below 250/255 across the full image).
That run exited cleanly with D3D12 validation enabled. This remains raw,
16-sample SSAO; filtering and upstream XeGTAO are still pending.

The 1080p GPU Off/SSAO/Off regression run also passed while the camera rotated
15.7034 radians over 117 frames: occluded pixel counts were 0 / 472231 / 0,
with zero invalid output values, clean exit and D3D12 validation enabled.
All seven focused lighting, shadow and frustum checks passed after the fix.
