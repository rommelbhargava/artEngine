# Sponza PBR material preview

The Windows viewer loads external glTF through `ART_SCENE_PATH` and renders
through QHWI with Slang shaders. It imports primitive draw ranges, authored
mesh transforms, UV0, vertex colors and metallic/roughness material parameters.
The first node referencing a mesh supplies its transform; mesh instancing is
still pending.

```powershell
$env:ART_SCENE_PATH = 'D:\git\engine\assets\sponza\glTF\Sponza.gltf'
$env:ART_VIEWER_DURATION_MS = '600000'
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe
```

Hold right mouse for smooth raw mouse look. Use WASD to fly, Q/E for height,
Shift to boost, Ctrl for precision, the wheel for speed, arrow keys to look and R
to reset. Escape releases capture. Input clears on focus loss.
The perspective projection preserves homogeneous clip W. Geometry uploads once;
the Slang vertex shader transforms it from 64-byte camera root constants per frame.
Two fence-protected frame slots avoid full queue waits between frames.

## Material model

- Base-color and emissive images use sRGB textures; metallic/roughness, normal
  and occlusion images use linear textures. COLOR_0 multiplies the base factor.
- The Slang material shader uses Cook-Torrance specular with GGX distribution,
  correlated Smith visibility and Schlick Fresnel. Metallic is the texture's B
  channel and roughness its G channel. Dielectric F0 is 0.04.
- Normal mapping uses a derivative tangent frame with normal scale. Occlusion
  strength affects the fixed ambient approximation, and emissive is additive.
- Opaque/masked draws write depth; alpha masks use the material cutoff.
  Blended draws are sorted by primitive mean depth and use a separate pipeline
  without depth writes. Material double-sided flags select culling behavior.
- Color mipmaps filter in linear light; normal mips are renormalized. The current
  sampler uses mip filtering, supported anisotropy (up to 16x), and repeat addressing. Authored glTF sampler states are
  not yet applied. Missing maps bind neutral defaults. Required images that
  cannot decode fail visibly with their path.
- Reinhard tone mapping and sRGB encoding target the UNORM swapchain.

## Current limits

This is the textured metallic/roughness material path, not completion of the
entire REN-001 ticket. Environment IBL, shadows, graph-driven physical resources,
incremental GPU scene caches and a renderer-owned camera contract remain.
Ambient lighting is fixed. Blend ordering is per primitive, and transparent
composition currently happens after tone mapping rather than in an HDR target.
The importer preview requires external image URIs, TEXCOORD_0 and no texture
transform; embedded images and texture-coordinate extensions are not supported.
The image decoder is Windows WIC (PNG/JPEG support), private to the integration.

## Recorded validation (2026-10-17)

- Sponza imports 103 primitives, 192,496 vertices and 786,801 indices.
- QHWI selected AMD Radeon PRO W7800, device `0x745e`, driver
  `9007201289044972`. The PBR run prepared 103 draw ranges and 72 textures
  including neutral defaults, completed upload/readback and presentation, and
  exited 0 without console debug warnings.
- Importer tests pass 44 assertions across three cases, including all five map
  references, material factors, vertex colors, UVs and alpha/double-sided data.
- `art_qhwi_image_check` verifies PNG decode, missing-file failure, linear-light
  color mips, normal renormalization and odd-size filtering.

These are build, data and hardware smoke checks. A reference-image comparison
and interactive evaluation of all material modes remain outstanding.

The native-resolution/FPS improvements and measurements are recorded in
[viewer performance](viewer-performance.md).
