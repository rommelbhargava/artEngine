# Authored thin-surface materials

This replaces the former material-name substring classifier and fixed transmission strength. There is no runtime `leaf`/`umbrella` name rule. An opaque material named `Umbrella_Leaf` remains opaque in the importer regression test.

The importer reads constant `KHR_materials_diffuse_transmission` factor and linear RGB color, with optional homogeneous thickness/attenuation data from `KHR_materials_volume`. Factors default to zero. Color and factor values are validated; invalid values and unsupported transmission/thickness textures fail explicitly rather than silently changing shading. This is a supported factor/color subset, not a claim of complete extension conformance or refractive glass support. Reference: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_diffuse_transmission

Diffuse reflection and transmission share energy: the transmitted fraction is removed from diffuse reflection; specular reflection is retained. Sun, point/spot, rectangle and environment lighting use the authored transmission data. Constant homogeneous attenuation uses thickness/attenuation-distance and Beer attenuation color. These constant sheet properties do not model curved refractive volumes or arbitrary thickness textures.

Raster and RT shaders receive the same authored material records. A dedicated read-only material SRV avoids encoding a flag in unlit fields or adding root constants. Descriptor reuse includes material-property identity, so materials sharing textures can still have different transmission. Metallic suppression is continuous `(1-metallic)`, with no binary metallic cutoff. Thin shadow traversal no longer ignores an entire source instance; only a near-origin numerical self-hit is suppressed, allowing other leaves in that instance to shadow the receiver.

## Downtown legacy asset profile

The source glTF files lack authored diffuse transmission. `config/materials/downtownwest.materials.gltf` is an explicit material authoring layer with exact source-relative file path plus glTF material index. Its 132 assignments cover 17 umbrella material slots (blue, dark grey and yellow) and 115 leaf/shrub material slots. Values are initial authored defaults, not measured physical coefficients. The accompanying CSV records each reviewed assignment. Opaque bark/trunks, twigs, metal, and unrelated cutouts are not assigned transmission. Adding a new asset requires an explicit reviewed assignment or properties in its glTF; its name alone does nothing.

`Run-DowntownWest.ps1` supplies this profile by default; `-MaterialProfile` selects another, and an empty profile path disables overrides. Direct viewer launches use `ART_MATERIAL_OVERRIDES` to supply the file. For standalone source parts, `ART_MATERIAL_ROOT` can identify the common source directory for exact relative identities. Original assets are not rewritten. Startup reports exact profile coverage and transmitted batch/instance counts.

## Validation

Importer tests check source factor/color/thickness, flat/instanced transport, explicit overrides, invalid-factor rejection, and name-independent opaque defaults. GPU tests vary factor, color and attenuation with an arbitrary material name, and preserve alpha holes and opaque shadows. The Downtown coverage test must match all 132 assigned identities and render each umbrella variant under the same lighting conditions.
