# asset-registry-basic

ASSET-001's headless proof: registers a texture and material, records the material dependency, loads CPU payloads and inspects the ready material. It has no RHI, graphics SDK or GPU dependency.

With the full configuration and test dependency cache prepared:

```powershell
cmake --preset windows-full
cmake --build --preset windows-full --target art_asset_registry_basic
ctest --preset windows-full -R '^art.asset_registry_basic$'
```

[Asset registry contract](../../libs/asset-core/README.md) · [Backlog](../../TASKS.md)
