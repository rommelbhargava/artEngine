# Temples of Cambodia multipart viewer

The viewer can load the exported scene from `D:\GLTFs` directly. It discovers
all `.gltf` and `.glb` files recursively, retains their authored node transforms,
and uses the existing instanced multipart rendering path.

Launch it after building the Release viewer:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer -- /m:2
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-TemplesOfCambodia.ps1
```

The launcher prints an export-progress warning when the Unreal export's
`progress.json` does not yet cover every actor. It still renders every available
part. The export presently reports batch 1 of 24 with zero of 11,903 actors
processed, so the 276 currently available glTF files only produce a sparse
partial scene. Re-run the launcher after the export completes to load the full
scene; no source assets are copied into this repository.

Options match the Downtown West launcher, including `-Width`, `-Height`,
`-DurationMs`, `-VSync`, `-NoShadows`, `-NoCulling`, `-NoLocalLights`, and
`-NoClusters`. Pass `-ScenePath` to use another export directory.
