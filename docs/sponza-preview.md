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

## Material-factor preview and fly input

The viewer now carries linear glTF `baseColorFactor` RGBA values through
`RenderScene` into a dedicated Slang material shader. The shader applies diffuse
lighting, Reinhard tone mapping and sRGB encoding for the UNORM swapchain.
Texture images, metallic/roughness evaluation, normal maps and alpha handling
remain REN-001 work; this is not the complete PBR baseline.

Click the viewer to focus it. WASD moves horizontally, Q/E moves vertically,
arrow keys look and R resets the camera. The fly path updates the vertex buffer
through QHWI with automatic resource-state tracking enabled.

Validation: the importer fixture preserves red RGBA factors for every vertex
(18 assertions across two importer tests). A one-second Sponza run completed on
the W7800 with no QHWI debug warnings in its console output. Keyboard movement
has not been automatically exercised by that smoke run.

The fly projection now preserves homogeneous W through the Slang vertex shader.
The GPU performs near-plane clipping and perspective-correct interpolation; the
preview no longer clamps pre-divided vertices to the near plane. The updated
path passed a one-second Sponza smoke run with no console debug warnings.
