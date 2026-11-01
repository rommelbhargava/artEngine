# Dependencies

Status: DEP-001 implemented. [manifest.json](manifest.json) is the source of dependency identities/provenance. Catch2 3.16.0 is adopted for test executables only; production targets remain independent.

| Component | Current state | Owner / entry point |
|---|---|---|
| Catch2 | 3.16.0, BSL-1.0, immutable archive/SHA256 recorded | tests only |
| QHWI | Candidate assessed in QHWI-001; not adopted/fetched. Its upstream FetchContent/download behavior must be removed or isolated before QHWI-002 | integrations/qhwi |
| cgltf | 1.15.0, MIT, immutable source archive/SHA256 recorded | private to integrations/asset-importers; enabled only by `ART_ENABLE_GLTF_IMPORTER=ON` |
| Dear ImGui | Candidate for later editor UI; not selected or fetched | apps/editor |
| JSON library, including nlohmann/json | Unselected; evaluate for command/config/MCP serialization | command serialization/integrations |
| Neural providers | Unselected, pending M8 | neural-runtime adapters |
| GitHub checkout action | v4.4.0, immutable commit in manifest/workflow | CI only |

The C++ standard library, CMake's built-in Threads discovery, OS SDK and installed compiler/runtime are platform/toolchain requirements rather than downloaded source dependencies. Record their actual versions with validation evidence. Downloads remain disabled by default. Testing-enabled builds require a prepared Catch2 archive cache; testing-disabled builds need none.

## Manifest contract

schema_version is 1. dependencies is an array of adopted archive-based source libraries. Every entry requires:

- name: unique lowercase package identifier.
- version: exact three-part release, optionally with a prerelease/build suffix; branches/latest are rejected.
- url: HTTPS artifact source.
- sha256: 64 lowercase hexadecimal digits covering the exact archive bytes.
- license: recorded license identifier, and license_file: licenses/<name>.txt containing upstream notices.
- owner, purpose and update_policy: named module/role, concrete need and update/validation procedure.
- configurations: nonempty selection from core, tests, engine.

ci_actions separately records name, exact version, full commit, upstream source, license/source URL, owner, purpose and update policy. Every workflow uses entry must match an approved full-commit identity. The action is tooling, not linked into the engine. Its MIT provenance was checked against the [official pinned license](https://github.com/actions/checkout/blob/11d5960a326750d5838078e36cf38b85af677262/LICENSE); no action source is vendored here.

When adding a library, inspect upstream license text and archive source, retain required notices, record obligations relevant to redistribution in THIRD_PARTY_NOTICES.md, and add the exact hash/entry before integrating. Review optional/transitive dependencies too: disable them or manifest them; top-level archive hashing is not permission to let upstream fetch more packages. QHWI's candidate identity, provisional revision/license and adoption plan are recorded in the [QHWI assessment](../docs/qhwi-assessment.md); it is not a manifest dependency until every shipped archive and notice is pinned and reviewed.

## Build integration and offline reproduction

All acquisition goes through cmake/ArtDependencies.cmake. Downloads default OFF. Invoke art_dependency_archive(name configuration output) only from the enabled feature's build path, then consume the verified local archive. Disabled tests/engine requests return before archive lookup or filesystem/network activity. An archive hit is verified every time; a missing offline archive fails with its expected cache path. Corruption fails instead of silently replacing content.

The cache is .dependency-cache/ (ignored by Git), with <name>-<sha256>.archive files. ART_DEPENDENCY_CACHE can select another prepared cache. Avoid concurrent writers to a shared cache; use a cache per build workspace.

For an adopted package, explicitly prime its archive once on a connected machine:

```powershell
cmake -DART_DEPENDENCY_NAME=<name> -DART_DEPENDENCY_SCOPE=tests -DART_ALLOW_DEPENDENCY_DOWNLOADS=ON -P cmake/PrimeDependencies.cmake
```

The command intentionally fails for a package not present in the manifest. For offline reproduction, copy the committed source tree and prepared cache to the offline machine with the documented toolchain, then run:

```powershell
cmake --preset windows-task-only -DART_ALLOW_DEPENDENCY_DOWNLOADS=OFF
cmake --build --preset windows-task-only
ctest --preset windows-task-only
```

Catch2 is currently the sole source dependency. Prime its tests archive once; subsequent task-only/full test builds use the verified cache offline. BUILD_TESTING=OFF requires no dependency archive. Hash-pinned source content is reproducible; floating hosted CI images/toolchain installations do not imply bit-identical binaries. When a corrupt cache file is found, investigate/re-prime that specific artifact from its recorded upstream source rather than weakening checks.

## Updating and validation

A dependency change updates manifest, retained license/notices, affected CMake clients and any ADR together. Explain why it is needed, verify source/hash independently against upstream, review release/license changes, and run relevant behavioral/architecture checks plus an offline-cache build. Keep dependencies private to adapters unless the public API truly requires them.

Configure always validates metadata and build acquisition paths. GitHub CI runs policy validation and both offline build configurations on pushes/PRs. Lexical CMake/workflow checks reject common bypasses (FetchContent, ExternalProject, CPM, direct downloads, unapproved system packages/actions); they are not a parser or a security boundary against deliberately obfuscated build scripts. Review remains required. Threads is the sole approved built-in find_package exception.

[Validation](../docs/dependency-validation.md) · [Third-party notices](../THIRD_PARTY_NOTICES.md) · [ADR-008](../docs/adr/ADR-008-third-party-policy.md) · [Backlog](../TASKS.md)

TEST-001 uses the first real pinned archive. See [test instructions](../tests/README.md) for setup, discovery, JUnit reporting and the separate GPU preset.

## LTC fit data

LIGHT-005 privately adopts the authors' GGX LTC data at commit `31e5e96b54f98f33098f8503003119ba2231a1c6`. The snapshot package, exact archive hash, custom redistribution license and required paper citation are retained in the manifest/notices. No fitter or transitive source library is compiled. See [area lighting](../docs/ltc-area-lights.md).

## Vendored meshoptimizer LOD subset

The QHWI adapter privately compiles meshoptimizer 1.3 from `third_party/meshoptimizer`. The immutable archive, hash, MIT notice, owner and update policy are recorded in the manifest. The subset was verified against that archive; `MeshoptimizerIntegrity.cmake` verifies each compiled/header/license file at configure time. This vendored path requires no acquisition during build and is absent when the QHWI integration is disabled. No transitive dependencies or upstream build scripts are used.
