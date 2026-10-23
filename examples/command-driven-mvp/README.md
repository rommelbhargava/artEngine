# command-driven MVP demo

`scripts/Run-MvpDemo.ps1` runs the M5 command-driven demonstration in one
repeatable flow. It imports the CC0 triangle-with-punctual-lights glTF fixture,
creates the 25-cell metallic/roughness material grid, enables shadows and GTAO,
captures a QHWI frame with temporal AO and camera-turn validation, then runs the
GPU AO mode-switch fixture. The mode-switch fixture changes Off/SSAO/XeGTAO and
zero-strength in one process, proving AO changes do not require a restart.

Run from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-MvpDemo.ps1
```

Outputs are written to `out/captures/mvp-demo/`: `manifest.json`, CLI/viewer/AO
logs, and `frame.ppm`. The script requires the Release QHWI build and the AMD
W7800 real-device path used by the GPU fixture.
