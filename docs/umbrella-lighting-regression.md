# Umbrella lighting regression

The comparison used detached worktree `D:/git/artEngine-umbrella-compare`, without changing the working branch. Revision `990a1de` is the parent of the first RT integration, `6bd3c77`; current baseline was `8fa01bc`.

Full Downtown West was rendered at camera `-0.07271,-0.00571,-0.14557,0,65` (960x720), under the umbrella in orig_00098. Saved settings, AO, fog and procedural sky were disabled. Source assets were not edited. Current raster-only lighting closely matches the pre-RT result. The first RT revision reproduces the current darkening. The isolated umbrella alone understated the loss; full-scene reflected geometry matters.

The cause is the unconditional removal of prefiltered environment specular whenever RT reflections are enabled in `6bd3c77`. Its few-sample, one-bounce reflection path replaces broad rough-surface lighting even though it lacks the old preintegrated environment coverage and complete secondary shading. This also affects metallic ribs and poles. RT sun shadows alone produce almost identical isolated umbrella images. The earlier appearance is not evidence of a previously implemented fabric transmission model; the exported umbrella is opaque.

The fix uses a complementary roughness blend: RT weight fades from full at perceptual roughness 0.35 to zero at 0.8, while environment specular receives the remaining weight. At unit gain the terms are blended rather than added at full strength. Zero RT gain restores the environment fallback; gains above one can still boost the glossy RT contribution. Glossy mirror reflections and RT sun shadows remain available. Roughness blending is a bounded quality policy for this low-sample renderer, not a complete transmission or multi-bounce GI solution. It intentionally does not force every material to exactly match the pre-RT image.

## Reproduction

`scripts/Compare-Umbrella.ps1` captures the same full-scene camera for any supplied viewer executable. `-RayShadows 0 -RayReflections 0` provides a raster reference. Build `990a1de` and `6bd3c77` in the detached worktree; capture labels `umbrella-city-old` and `umbrella-first-rt`. Current pre-fix label is `umbrella-city-current`; corrected label is `umbrella-fixed`.

`python tests/umbrella_capture_check.py out/captures` compares the fabric/rib region (80,40)-(850,500). Mean RGB absolute difference from pre-RT was 8.935/255 before and 2.898/255 after (67.6% lower). First-RT/current difference was 1.115/255. Captures and GPU-validation logs live in out/captures under those labels. The small remaining difference includes intended RT reflection changes; no exact historical-image equality is claimed.

The ray regression suite adds rough-reflection on/off exact image equality and zero-gain environment restoration, alongside the existing mirror reflection, alpha, sun shadow, fog, resize and editing checks.

Validation completed: Release viewer build, 22 real-GPU ray regression cases and the full-scene historical umbrella ROI check pass. Mirror reflection coverage remains 12,031 pixels; alpha/fog image checks remain unchanged. Fixed umbrella capture and first-RT capture both completed with no GPU validation warnings/errors.
