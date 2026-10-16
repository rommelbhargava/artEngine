# IMPORT-001 validation

IMPORT-001 adds an opt-in, CPU-only glTF adapter. cgltf 1.15.0 is pinned to upstream commit `bbeb5b0b070ddacddac6852fb72143eb68454937`, an exact codeload archive SHA-256, MIT notice, and offline cache procedure. It is private to `art_asset_importers`; no public header exposes cgltf types.

The importer parses and validates before mutating `AssetRegistry`, loads required buffer data, and produces ready texture, material, mesh, and scene assets. It records texture/material/mesh/scene dependency edges. Material payloads retain the base-color factors, metallic factor, and roughness factor; mesh payloads retain primitive, vertex, and index counts. Scene payloads retain the original source bytes.

The in-repository triangle fixture contains a mesh, indexed geometry, an image reference, a PBR material and a scene. Focused offline-cache tests passed on 2026-10-15:

| Check | Result |
|---|---|
| valid fixture creates ready assets and expected reference edges | pass |
| malformed source returns `ImportFailed` with no assets registered | pass |
| missing external buffer returns `ImportFailed` with no assets registered | pass |

```powershell
cmake -S . -B out/build/windows-importer -G "Visual Studio 17 2022" -A x64 -DART_ENABLE_ENGINE=ON -DART_ENABLE_GLTF_IMPORTER=ON -DART_ALLOW_DEPENDENCY_DOWNLOADS=OFF
cmake --build out/build/windows-importer --config Debug --target art_gltf_importer_tests
ctest --test-dir out/build/windows-importer -C Debug -R '^importer\\.' --output-on-failure
```

This delivery does not decode image pixels, unpack vertex attributes into a renderer format, import animation/skins/cameras, or provide transactional rollback after an allocation failure. Those conversions belong to scene, renderer, animation, and later importer refinement work.
