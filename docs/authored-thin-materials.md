# Authored thin-surface materials

This replaces the former material-name substring classifier and fixed transmission strength. There is no runtime `leaf`/`umbrella` name rule. An opaque material named `Umbrella_Leaf` remains opaque in the importer regression test.

The importer reads `KHR_materials_diffuse_transmission` factor, linear RGB color, factor-alpha texture and sRGB color texture, with optional homogeneous thickness/attenuation data from `KHR_materials_volume`. Factors default to zero. Color and factor values are validated; invalid values and unsupported thickness textures fail explicitly rather than silently changing shading. This is a diffuse-transmission factor/color/texture implementation with constant homogeneous attenuation, not a claim of complete extension conformance or refractive glass support. Reference: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_diffuse_transmission

Diffuse reflection and transmission share energy: the transmitted fraction is removed from diffuse reflection; specular reflection is retained. Sun, point/spot, rectangle and environment lighting use the authored transmission data. Constant homogeneous attenuation uses thickness/attenuation-distance and Beer attenuation color. These constant sheet properties do not model curved refractive volumes or arbitrary thickness textures.

Raster and RT shaders receive the same authored material records. A dedicated read-only material SRV avoids encoding a flag in unlit fields or adding root constants. Descriptor reuse includes material-property identity, so materials sharing textures can still have different transmission. Metallic suppression is continuous `(1-metallic)`, with no binary metallic cutoff. Thin shadow traversal no longer ignores an entire source instance; only a near-origin numerical self-hit is suppressed, allowing other leaves in that instance to shadow the receiver.

## Downtown legacy asset profile

The source glTF files lack authored diffuse transmission. `config/materials/downtownwest.materials.gltf` is an explicit material authoring layer with exact source-relative file path plus glTF material index. Its 132 assignments cover 17 umbrella material slots (blue, dark grey and yellow) and 115 leaf/shrub material slots. Values are initial authored defaults, not measured physical coefficients. The accompanying CSV records each reviewed assignment. Transmission color maps are explicitly assigned from the source fabric/leaf color textures, preserving patterned material detail. Opaque bark/trunks, twigs, metal, and unrelated cutouts are not assigned transmission. Adding a new asset requires an explicit reviewed assignment or properties in its glTF; its name alone does nothing.

`Run-DowntownWest.ps1` supplies this profile by default; `-MaterialProfile` selects another, and an empty profile path disables overrides. Direct viewer launches use `ART_MATERIAL_OVERRIDES` to supply the file. For standalone source parts, `ART_MATERIAL_ROOT` can identify the common source directory for exact relative identities. Original assets are not rewritten. Startup reports exact profile coverage and transmitted batch/instance counts.

## Validation

Importer tests check source factor/color/thickness, flat/instanced transport, explicit overrides, invalid-factor rejection, and name-independent opaque defaults. GPU tests vary factor, color and attenuation with an arbitrary material name, and preserve alpha holes and opaque shadows. The Downtown coverage test must match all 132 assigned identities and render each umbrella variant under the same lighting conditions.


## Final validation evidence

All 132 profile identities match in the full Downtown scene, producing 254 transmitting batches / 5,467 instances. Blue, dark-grey and yellow umbrella views and an actual tree-leaf canopy view complete with no GPU validation errors. Captures: out/captures/authored-{blue,grey,yellow,leaf}.png; logs use the same names.

An unoccluded backlighting on/off comparison uses the actual three umbrella meshes/maps. Average RGB increase in the canopy ROI is blue +25.74, grey +5.31, yellow +28.53 (8-bit levels). Different pigments and occlusion naturally produce different brightness; consistency means applying the same authored BSDF, not forcing every canopy equally bright. Scripts: Test-DowntownMaterials.ps1 for full-scene coverage and Test-DowntownMaterialVariants.ps1 for independent backlighting response.

Seven material-property GPU cases verify factor, red/blue tint, constant thickness attenuation and separate factor-alpha/color-RGB texture regions. Thin-sheet/leaf tests preserve alpha holes and opaque blocker shadows. The existing 22 ray cases retain mirror coverage and fog/resize/edit behavior. Importer tests preserve the legacy material blob prefix; authored properties and texture dependencies are retained in its versioned THN1 extension.

All material maps currently share the preview's single UV stream; incompatible native per-map UV mappings fail explicitly. Thickness textures, curved-volume refraction and colored shadow transmittance are not implemented by this constant-thickness diffuse-sheet model. Diffuse transmission color textures are sRGB RGB; factor textures use linear alpha. The scalar RT sun-visibility buffer remains a real-time approximation. These limits do not require a name-based opt-in.

Launch with the explicit Downtown profile:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1 -RayTracing -NoSavedSettings
```

The final textured profile also completed a 180-frame, full 360-degree Downtown camera rotation with GPU validation and no errors (out/captures/authored-material-spin.log).
