# SKY-001 - Atmospheric sky and volumetric clouds

The **Atmosphere and volumetric sky** panel controls a sun-driven atmosphere
and a world-space, ray-marched cloud layer. Both are enabled by default.

From the repository root, after building Release:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-SkyDemo.ps1
```

The demo generates a small local glTF fixture, puts the camera above it, and
runs indefinitely. RMB/WASD moves the camera. The same controls work in Downtown:

```powershell
$env:ART_SKY="1"
$env:ART_AO_DEBUG="0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

## Controls and coordinates

- **Atmospheric sky**, **Sky exposure**, **Rayleigh scattering**, and **Mie haze**
  control the background. Sun direction/intensity use **Directional lighting**.
- **Volumetric clouds**, **Cloud coverage**, **Cloud density**, and **Cloud
  self shadows** control the cloud field and its sunlight attenuation.
- **Cloud base**, **Cloud thickness**, **Cloud frequency**, and **Cloud march
  steps** control layer placement, shape and quality. Steps range from 16 to 96.
- **Cloud wind** and direction animate density in world space, independently
  of the camera. Zero wind freezes motion.
- **Sky observer altitude** and **Sky meters per scene unit** map the viewer's
  normalized scene into sky coordinates. Defaults are 100 m and 1000 m/unit.
  Scene-camera Y contributes to observer altitude; cloud positions include camera
  XYZ. Cloud base/thickness defaults are 2000/1000 m.
- **Replace imported sky meshes** temporarily hides meshes named SkySphere,
  SkyDome, SkyBox, or exactly Sky, ignoring case/separators. Downtown contains
  imported sky spheres. Ordinary unlit objects and names such as Skyscraper
  are preserved. Disabling replacement or the atmosphere restores the meshes.
  Source assets and instance deletion state are unchanged.

Imported mesh names are carried as importer metadata. The app classifies sky
meshes and passes a neutral flag to QHWI. Replacement affects scene/depth/shadow
recording and picking. Toggling it invalidates the sun shadow cache.

## Rendering

All GPU work uses QHWI and offline Slang. Atmosphere/cloud functions share the
existing fog composition subpass and its two fenced 512-byte upload buffers;
no larger deferred push-constant packets or extra GPU allocations were added.
The shared depth prepass is required. AO-only debug bypasses sky composition.

The atmosphere integrates single Rayleigh and Mie scattering in a spherical
Earth-sized shell: 16 view samples, six optical-depth samples toward the sun,
exponential 8/1.2 km density scale heights, ground occlusion, and an attenuated
sun disk. Coefficients and exposure are appearance-tunable approximations.
Radiance is mapped to display color using an exponential curve and sRGB encoding.

Clouds are actual participating volumes, not a skybox texture. A bounded slab
contains two-octave procedural 3D density with shaped bottom/top profiles. The
view march integrates extinction and single sun scattering; four samples toward
the sun estimate cloud self-shadowing. Coverage or density zero is neutral.
Clear background rays receive atmosphere behind the clouds; foreground rays clip
cloud integration at opaque/alpha-tested scene depth. Local fog cubes compose
in front of the distant sky/cloud layer, then the UI is drawn.

## Limits

This is a first full-resolution implementation, with no atmosphere lookup tables,
multiple scattering, temporal history, cloud erosion/detail textures, weather
maps, or reduced-resolution reconstruction. Low step counts can band or alias.
Clouds use a flat layer with a 100 km distance limit; atmospheric curvature does
not curve the clouds. Cloud shadows are self-shadows, not shadows cast onto the
scene. Terrain does not shadow the distant cloud layer. The existing IBL remains
independent, so changing the sky does not yet regenerate ambient illumination
or reflections. Fog/sky composition remains in display space; overlapping local
fog and clouds are layered rather than integrated in one global medium. Controls
and edits autosave with [per-scene settings](scene-settings.md). This work does not complete broader renderer/MVP gates.

## Startup overrides

`ART_SKY`, `ART_CLOUDS`, `ART_SKY_REPLACE_IMPORTED`, `ART_CLOUD_SHADOWS` use 0/1.
Other settings mirror the controls: `ART_SKY_EXPOSURE`, `ART_SKY_RAYLEIGH`,
`ART_SKY_MIE`, `ART_CLOUD_COVERAGE`, `ART_CLOUD_DENSITY`, `ART_CLOUD_BASE`,
`ART_CLOUD_THICKNESS`, `ART_CLOUD_SCALE`, `ART_CLOUD_STEPS`, `ART_CLOUD_WIND_SPEED`,
`ART_CLOUD_WIND_ANGLE`, `ART_SKY_ALTITUDE`, and `ART_SKY_METERS_PER_UNIT`.
`ART_SKY_TIME=0` fixes cloud time for reproducible captures; `-1` uses elapsed time.

## Validation

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-Sky.ps1
```

Real-device image checks cover scattering and sun response, cloud contribution,
exact neutral density/coverage controls, deterministic fixed-time output,
self-shadow attenuation, foreground depth clipping, fog composition, imported
sky replacement/restoration, inside-cloud rendering, 96-step quality, resize and
camera rotation. A wind translation of 900 m matches the equivalent camera
translation within one output code value in the verified fixture. Captures/logs
are saved under `out/captures/sky-validation`.

W7800/QHWI D3D12 Release: all 21 sky fixtures exited zero with graphics
validation enabled, including two actual resize/aspect changes and a 9-second
rotation test (final yaw 12.5326 radians). Fourteen focused importer, scene,
lighting, fog, shadow and frustum checks passed. All 17 existing fog/god-ray
fixtures and their physical/image references still pass with sky disabled.
The demo launcher was smoke-tested at 960x540; clear, cloudy and sun-facing
captures were visually inspected. These checks establish the bounded feature,
not visual parity with a production weather renderer or a general FPS target.

Downtown with sky replacement, clouds, SSAO, local fog and graphics validation:
two imported sky batches were recognized; 100 frames completed over 12.18
seconds at 1280x720, final yaw 13.8391 radians (more than two full turns), clean
exit, complete shared-lighting teardown, and no reported graphics validation
warnings/errors. The combined city capture was visually inspected. The 8.21 FPS
validation run includes expensive city shadow redraw and CPU validation; it is
not a performance target or an isolated sky cost measurement.
