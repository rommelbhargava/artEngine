# Sponza geometry preview

The Windows QHWI viewer can load an external glTF file through `ART_SCENE_PATH`.
It parses glTF buffers with cgltf, flattens primitive `POSITION` accessors and
indices, converts the aggregate bounds to an isometric clip-space preview, then
uploads and draws the indexed mesh through the private QHWI adapter.

```powershell
$env:ART_SCENE_PATH = 'D:\git\engine\assets\sponza\glTF\Sponza.gltf'
$env:ART_VIEWER_DURATION_MS = '60000'
.\out\build\windows-gltf-qhwi\apps\viewer\Debug\art_viewer.exe
```

This is a geometry milestone, not the final Sponza renderer. It has no scene
node transforms, perspective camera controls, textures, material binding or
lighting yet. Those are renderer and render-graph follow-up work.

## Recorded validation

On 2026-10-17, the viewer imported the supplied `Sponza.gltf` on Windows x64:

- 103 primitives, 192,496 vertices and 786,801 indices;
- QHWI selected AMD Radeon PRO W7800 (`0x745e`);
- device enumeration and deterministic GPU upload/readback completed before
  the indexed presentation path ran.

The preview now uses a depth attachment. Node transforms, a perspective camera,
materials, textures and lighting are still renderer work, so this evidence does
not claim PBR-complete Sponza rendering.
