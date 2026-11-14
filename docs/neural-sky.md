# Neural sky (MLDSM)

In the viewer, open **Atmosphere -> Sky and clouds -> Sky model** and select
**Neural sky (MLDSM)**. Keep **Atmospheric sky** enabled. **Neural haze
(turbidity)** adjusts the trained haze range; Lighting's sun direction/intensity
and Sky exposure remain live. Both model and haze save in the scene settings
JSON and load next time. Existing settings default to the original atmosphere.
For an unsaved scene, `ART_SKY_MODEL=1` and `ART_SKY_TURBIDITY=2` set startup
values. A scene's saved settings take precedence over these initial defaults.

The implementation follows Satilmis et al.,
[A Machine-Learning-Driven Sky Model](https://thomasbashfordrogers.com/Papers/MLDSM.pdf):
6 inputs, 12 hidden neurons, 3 outputs, rational activation, inverse radiance
scaling, and sun-relative coordinate rotation. We trained our own weights on
artEngine's atmosphere; we did not obtain the authors' trained weights.
See [model provenance and training](../assets/neural-sky/README.md).

## Scope

- Neural inference runs in Slang through QHWI, with no Python/runtime ML dependency.
- This model is a daytime clear-sky dome trained at 100 m altitude. It does not
  learn volumetric clouds, fog, weather evolution, or a 3D atmosphere.
- Clouds and fog retain their existing ray-marched paths and shadowing.
- The solar disk is separate, with analytical atmospheric extinction.
- Below the horizon (or with the sun below it), the analytical atmosphere handles
  the view. Neural mode uses matching fixed altitude/Rayleigh/haze parameters
  there. Camera altitude does not change the learned dome. The observer-altitude
  and meters-per-unit controls still affect cloud placement.
- Rayleigh/Mie sliders are disabled in neural mode because those are not
  independent inputs to the trained model. Its haze parameter is a synthetic
  Mie scale, not a calibrated meteorological turbidity measurement.
- IBL/environment lighting and reflection miss radiance remain separate; choosing
  this sky does not rebake the environment or replace those systems.
- The current validation is on D3D12/W7800. No Vulkan runtime validation is claimed.

## Validation

Build:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer art_scene_settings_check art_neural_sky_gpu_check
python tests/neural_sky_check.py
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_neural_sky_gpu_check.exe out/tests/neural-sky.bin
ctest --test-dir out/build/windows-gltf-qhwi -C Release -R art.scene_settings_check --output-on-failure
python tests/neural_sky_render_check.py
python tests/neural_sky_city_check.py
```

The Python offline checks require numpy, torch and Pillow. They generate assets,
weights or captures only under the indicated output directories. The city test
requires the existing local Downtown West source and makes a copy of settings;
`--settings path/to/settings.json` can supply a starting scene configuration.
It never modifies or uploads the source scene.

- Independent 20,000-sample test: 9.86% HDR radiance NRMSE; 1.02% linear
  tone-mapped RMSE at unit intensity/exposure. Circumsolar radiance is harder to
  fit than the smooth sky. This remains an approximation of its teacher.
- Real GPU readback: 5,000 samples, including joint sun/view rotations through
  0, 90, 180 and nearly 360 degrees; max scaled CPU/GPU difference 2.02e-6.
- Real viewer captures at sun elevations 5/35/85 degrees: sRGB RMSE
  0.86% / 0.33% / 0.43% versus the teacher, same camera/settings.
- Clear-sky 960x540 W7800 test (clouds/fog/UI disabled): measured fog/sky pass
  0.190-0.213 ms analytical versus 0.0557 ms neural. This is sky-pass timing,
  not a claim of a comparable whole-scene FPS improvement.
- Saved model/haze round-trip passed. Both normal and ray-fog shader variants
  compile. Runtime captures passed D3D12 validation without warnings/errors.

Reference/learned hemisphere comparisons, viewer A/B images, metrics and logs:
`out/captures/neural-sky/`. City rotation capture/log:
`out/captures/neural-sky-city/`.

Downtown West integration: 585 frames / 20.05 seconds at locked 640x360,
29.17 FPS, 29.73 ms whole GPU frame. Clouds, fog, wind and all ray paths
were enabled; the camera rotated through more than four full turns. No D3D12
validation warnings/errors. This stress result includes approximately 12.18 ms
of tree wind plus acceleration-structure rebuild work.

The actual Atmosphere tab and expanded Sky and clouds panel were inspected.
Desktop capture/input access failed before the dropdown could be clicked;
interactive switching itself was not verified through automation. The compiled
control wiring, shader mode selection, and JSON round-trip were tested separately.
