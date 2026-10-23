# asset-importers

Status: IMPORT-001 implemented. Layer: adapter. Target: `art_asset_importers`.

## Purpose and ownership

Translate glTF 2.0/GLB source geometry summaries, PBR material factors, image references and scene references into engine-owned CPU assets.

Importer owns temporary parse memory; output asset data owns all retained values.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core; pinned importer libraries. The first importer uses cgltf 1.15.0 privately from the hash-verified archive recorded in dependencies/manifest.json.

No GPU upload, renderer or public importer types; rendering conversion happens elsewhere.

`GltfImporter::ImportFile` is synchronous and CPU-only. It parses and validates before registering output assets, loads referenced glTF buffers, and creates ready texture, material, mesh and scene assets. Material-to-texture, mesh-to-material, and scene-to-mesh edges are recorded in `AssetRegistry`. Its public header exposes only artEngine handles and report values; cgltf declarations and include paths remain private.

The importer is opt-in: configure with `ART_ENABLE_ENGINE=ON` and `ART_ENABLE_GLTF_IMPORTER=ON`. Disabled builds do not acquire or extract cgltf. Calls require the registry's external synchronization. Malformed sources and missing buffer files return `ImportFailed` without registering assets. Renderer adapters may consume the neutral punctual-light records; the importer never allocates GPU resources.

## Initial delivery

IMPORT-001 is complete. The licensed in-repository triangle fixture verifies mesh/material/texture/scene references and PBR factor preservation. Focused tests also verify malformed and missing-buffer errors. The importer also translates authored `KHR_lights_punctual` point, spot and directional nodes into neutral CPU light records with world-space transforms; the fixture covers point/spot position, direction and intensity. See [importer validation](../../docs/gltf-importer-validation.md).

```powershell
cmake -DART_DEPENDENCY_NAME=cgltf -DART_DEPENDENCY_SCOPE=engine -DART_ALLOW_DEPENDENCY_DOWNLOADS=ON -P cmake/PrimeDependencies.cmake
cmake -S . -B out/build/windows-importer -G "Visual Studio 17 2022" -A x64 -DART_ENABLE_ENGINE=ON -DART_ENABLE_GLTF_IMPORTER=ON
cmake --build out/build/windows-importer --config Debug --target art_gltf_importer_tests
ctest --test-dir out/build/windows-importer -C Debug -R '^importer\\.' --output-on-failure
```

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

The preview report also exposes UV0, vertex colors, primitive draw ranges and five
material image references with factors, alpha and double-sided settings. It keeps
all material texture dependencies in the CPU registry. Current preview limitations
are documented in [Sponza preview](../../docs/sponza-preview.md).

## Multipart glTF scenes

The complete Downtown West directory can now be loaded with retained node
instances and shared geometry/material resources. See
[city launch and validation](../../docs/downtownwest.md).
