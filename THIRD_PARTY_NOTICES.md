# Third-party inventory and notices

No third-party C++ source library is linked, vendored or redistributed by the current artEngine targets. Source library adoption requires a manifest entry and upstream license text in dependencies/licenses/<name>.txt before integration.

## CI tooling

actions/checkout v4.4.0 is referenced by immutable commit 11d5960a326750d5838078e36cf38b85af677262. It is an MIT-licensed upstream GitHub action, executed by CI rather than shipped as engine code. [License and copyright notice at the pinned source](https://github.com/actions/checkout/blob/11d5960a326750d5838078e36cf38b85af677262/LICENSE). Its source/provenance/owner/update policy are recorded in dependencies/manifest.json. No action source is copied into this repository.

Installed compiler standard libraries, SDKs, Git, CMake and hosted runner images are toolchain/platform components, not adopted source packages. Record versions with validation evidence; this inventory does not replace their upstream notices if a future distribution bundles them.

Catch2, QHWI, Dear ImGui, JSON/import/neural libraries are candidates, not adopted dependencies. Their versions, licenses and notices remain to be assessed when selected.
