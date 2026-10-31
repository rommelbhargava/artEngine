# APP-003 - Per-scene viewer settings

The viewer now automatically loads and saves presentation settings for each
scene. Restart the viewer once to use this feature in a newly built executable.

For a scene directory, settings are stored inside it:

```text
D:\git\thirdlife\gltf\downtownwest_complete\parts\artEngine.settings.json
```

For a glTF/GLB file, the sidecar is `<filename>.artEngine.settings.json`, in the
same folder. The file is created on the first successful settings-enabled run.
Loading occurs after scene/resources are prepared, before the first scene frame.

## Saved preferences

- Sun direction/intensity, shadows, cascade distance/blending, culling and cache.
- Local point/spot/area toggles, clustered lighting and gain.
- IBL enable, rotation and exposure.
- AO method, radius, strength, bias and AO-only debug.
- Atmosphere/cloud controls, imported sky replacement and wind parameters.
- Fog controls and all box positions, sizes, colors, densities and enable states.
  Deleting the last box saves an empty array; startup fog seeding cannot recreate
  deleted boxes after a valid settings load.
- Frustum culling, camera position/yaw/pitch, and mouse-wheel speed multiplier.

Runtime counters, GPU timings, frame history, animation elapsed time, capability
flags and transient selection state are not saved. Existing glTF object movement
and deletion remain session edits; this JSON is not a scene-authoring format.
No source glTF/material/texture data is modified.

The **Scene settings** panel shows the exact file, pending/saved status and errors.
**Save settings now** forces a write immediately. Otherwise writes are throttled
to at most one every 750 ms while preferences change, and pending changes flush
on normal exit. Unchanged runtime metrics cause no writes. The frame loop uses a
small preference fingerprint; JSON construction and disk I/O happen only at saves.

## Load precedence and overrides

Built-in defaults and startup environment values are applied first. A valid JSON
then restores the scene's saved preferences, including camera pose and fog boxes.
Consequently, a launcher default does not reset a previously saved setting.

- `ART_SCENE_SETTINGS=0` disables both load and save for this run.
- `ART_SETTINGS_FILE` selects an alternative JSON path, useful for read-only
  scene folders or named profiles. It still records/checks the source scene.
- The sky and fog demo launchers use separate profiles in
  `out/settings/sky-demo.json` and `out/settings/fog-demo.json`.
- Regression launchers explicitly disable persistence, except the dedicated
  settings test, which uses a unique isolated directory under `out/tests`.

The default sidecar names are ignored by Git. To intentionally version a shared
profile, choose a different filename with `ART_SETTINGS_FILE` or explicitly add
the sidecar. JSON records the canonical source path to prevent accidentally
loading another scene's profile. If moving a scene/profile to a new location,
update its `scene` field or start a new profile.

## JSON schema and failure behavior

Version 1 contains `scene`, `sun`, `lights`, `ibl`, `ao`, `sky`, `fog`, `viewer`
and `camera`. Values use the viewer's normalized scene coordinates; camera angles
are radians. Sections may be omitted to keep initialized defaults. A loaded
profile owns fog placement: omitted/empty box lists do not spawn demo-default
boxes. Fog vectors have
exactly three components and at most three boxes are supported. Numeric settings
are checked for finiteness and clamped to supported ranges. Unknown fields are
ignored on load and are not preserved when a profile is rewritten.

Parsing validates a candidate before applying any changes. Malformed JSON,
unsupported versions, mismatched scene identity and invalid field types keep
startup settings and display an error. The original file is preserved and
autosave pauses for that session; repair/rename the file and reopen the scene.
Unreadable/unwritable paths never prevent scene rendering. Write errors remain
visible in the panel and logs; ordinary write failures retry on later save ticks.
Detected external file changes pause saving to avoid silently replacing another
editor/viewer's preferences. This is an optimistic timestamp check, not a
distributed configuration service.

Writes use a temporary file in the destination directory, close/flush the file,
then replace the destination with Windows `MoveFileExW` using replacement and
write-through flags. A failed write preserves the previous destination and
removes its temporary file. This avoids partially rewritten JSON; it does not
promise recovery of changes made immediately before a process/power failure.

JSON support reuses the pinned QHWI/qre vendored nlohmann JSON 3.11.3 header
(MIT license); no new dependency download or public-header dependency was added.

## Validation

```powershell
ctest --test-dir out/build/windows-gltf-qhwi -C Release --output-on-failure -R scene_settings
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-SceneSettings.ps1
```

Focused tests cover directory/file sidecars, round trips, camera/speed and fog
restoration, changed preferences, throttling, unchanged runtime counters,
shutdown flush, deleted volumes, invalid JSON/types/vectors/version, large input,
range clamping, Unicode paths, write failure and external-change detection.
The real-viewer test requires identical captured images after restoring settings
despite conflicting startup camera/sky/fog values, visible effects from edited
JSON, persisted fog deletion and nonfatal handling of malformed JSON.

Release validation: 49 internal persistence checks passed, together with all 15
focused CTests covering settings, importer, scene, fog, lighting and shadows.
Four real-viewer D3D12 runs passed: initial save, exact-image restoration with
conflicting startup values, edited JSON/deleted fog restoration, and malformed
JSON fallback with the original file preserved. Graphics validation was enabled.

FOG-002 adds persisted volumetric shadow softness and fog diagnostic view.
The expanded persistence check passes 50 internal checks, including both fields.
