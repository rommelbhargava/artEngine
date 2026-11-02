# Scene Studio controls

The viewer inspector groups controls into Scene, Lighting, Atmosphere and Performance tabs. FPS and save status stay visible while each tab scrolls independently. F1 or the window close button hides the inspector; the compact HUD restores it. Segoe UI is loaded from the installed Windows fonts, with the bundled ImGui font as fallback.

Scene contains object selection/position, session-only deletion, navigation help and saved preferences. Lighting contains sun, environment, ray tracing, AO and local lights; advanced raster and ray settings are collapsed. Atmosphere puts fog placement and selected-box editing before scattering/debug controls, with sky/cloud settings alongside them. Atlas fog softness is disabled while ray-traced volume visibility is active. Performance retains CPU/GPU timings, frame history, geometry/memory statistics and Tracy connection information.

Render controls keep the existing JSON persistence behavior. Object edits remain session-only. Delete does not remove a selected object while a text/numeric field owns text input.

Validation: Release build, live layout inspection, GPU-debug captures, two automated viewport resizes, and camera/settings CTests pass. Final screenshot: out/captures/ui-scene-studio.png. No D3D12 validation errors or live-resource warnings were reported. Full automated interaction coverage of every widget is not claimed.


The FPS header includes a proportional GPU-task bar. Hover for all task milliseconds and percentages, including small segments. PBR excludes nested composition time; Other covers unassigned frame time. CPU and GPU overlap, so GPU segments do not add up to the wall-clock FPS period. Samples are delayed; the display normalizes summed scopes if timing noise exceeds the frame measurement. UI capture: out/captures/task-bar.png; GPU-debug smoke log: out/captures/task-bar-smoke.log.
