# Sponza geometry preview

The Windows QHWI viewer can load an external glTF file through `ART_SCENE_PATH`.
It parses glTF buffers with cgltf, flattens primitive `POSITION` accessors and
indices, normalizes the aggregate bounds into a fixed perspective camera, then uploads
and draws indexed, normal-aware geometry through the private QHWI adapter.

```powershell
$env:ART_SCENE_PATH = 'D:\git\engine\assets\sponza\glTF\Sponza.gltf'
$env:ART_VIEWER_DURATION_MS = '60000'
.\out\build\windows-gltf-qhwi\apps\viewer\Debug\art_viewer.exe
```

This is a lit geometry milestone, not the final Sponza renderer. A Slang shader
uses imported vertex normals and a fixed directional light. Scene node transforms,
interactive camera controls, textures, material binding and PBR remain renderer
and render-graph follow-up work.

## Recorded validation

On 2026-10-17, the viewer imported the supplied `Sponza.gltf` on Windows x64:

- 103 primitives, 192,496 vertices and 786,801 indices;
- QHWI selected AMD Radeon PRO W7800 (`0x745e`);
- device enumeration and deterministic GPU upload/readback completed before
  the indexed presentation path ran.

The preview now uses a depth attachment, fixed perspective framing and imported
normal-based directional lighting. Node transforms, material textures and PBR are
still renderer work, so this evidence does not claim PBR-complete Sponza rendering.
