# Temples of Cambodia multipart viewer

The viewer loads `D:\GLTFs\TemplesOfCambodia_01_01_Exterior\TemplesOfCambodia_01_01_Exterior.gltf`
through the instanced scene path. It retains authored node transforms and material
factors. The current preview does not yet carry a secondary UV set or texture
transform into the Slang material layout, so affected texture views are omitted
and reported while their material factors remain active.

Launch it after building the Release viewer:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer -- /m:2
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-TemplesOfCambodia.ps1
```

The launcher prints an export-progress warning when the Unreal export's
`progress.json` does not yet cover every actor. It loads the specified scene file
directly; no source assets are copied into this repository.

The scene uses hundreds of 4K PNG textures. The launcher sets
`ART_TEXTURE_MAX_DIM=512`, which downsizes during decode before GPU upload and mip
generation. This keeps startup and texture memory bounded for the full scene.
Set a larger value deliberately when validating higher-detail material work.

The launcher sets `ART_SCENE_SCALE=10`. Every instance transform, center and
preview-light range is multiplied uniformly; point/spot intensities scale by the
square of that factor, while rectangular-light radiance remains unchanged. The
camera pose, movement speed, far plane and cascade shadow distance scale with the
scene too, so clipping, clustered light assignment and shadows retain their
previous relationships. The source glTF remains unmodified.

## Runtime object editing

Left-click a scene object outside the ImGui overlay to select the nearest active
instance under the cursor. The overlay's **Scene editing** panel shows its
instance ID, provides a world-space `Position` control, and can delete it. The
`Delete` key works when an ImGui field is not active. Moving or deleting updates
the GPU instance buffer and makes the shadow atlas refresh; deleted instances are
also removed from camera and shadow-caster culling. These edits exist only while
the viewer runs and never alter the Cambodia glTF or its textures.

Options match the Downtown West launcher, including `-Width`, `-Height`,
`-DurationMs`, `-VSync`, `-NoShadows`, `-NoCulling`, `-NoLocalLights`, and
`-NoClusters`. Pass `-ScenePath` to use another glTF/GLB scene file.
