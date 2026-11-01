# Third-party inventory and notices

## Catch2 — test-only

Version: 3.16.0. Upstream release commit: 317ac1ed4c0bb6e6b91eafc817e05c488feffcb3.
Source: https://github.com/catchorg/Catch2/tree/317ac1ed4c0bb6e6b91eafc817e05c488feffcb3
License: Boost Software License 1.0 (BSL-1.0). The complete upstream license is retained in dependencies/licenses/catch2.txt. Preserve the upstream copyright/license notices when redistributing source copies; the verified archive retains original source notices. No Catch2 source is vendored into first-party code.

Catch2 is linked only into test executables. Production libraries and builds with BUILD_TESTING=OFF do not link/download/extract it. The exact archive URL/SHA256, owner and upgrade procedure are recorded in dependencies/manifest.json.

## cgltf — private importer dependency

Version: 1.15.0. Upstream release commit: bbeb5b0b070ddacddac6852fb72143eb68454937.
Source: https://github.com/jkuhlmann/cgltf/tree/bbeb5b0b070ddacddac6852fb72143eb68454937
License: MIT. The complete upstream notice is retained in dependencies/licenses/cgltf.txt. Preserve the copyright and license notice when redistributing source copies. cgltf is extracted from the verified archive only for an opt-in build and is not exposed by public artEngine headers.

cgltf is compiled only into `art_asset_importers` when `ART_ENABLE_GLTF_IMPORTER=ON`. The exact archive URL/SHA256, owner and upgrade procedure are recorded in dependencies/manifest.json. Disabled importer builds neither acquire nor extract it.

## CI tooling

actions/checkout v4.4.0 is referenced by immutable commit 11d5960a326750d5838078e36cf38b85af677262. It is an MIT-licensed upstream GitHub action, executed by CI rather than shipped as engine code. [License and copyright notice at the pinned source](https://github.com/actions/checkout/blob/11d5960a326750d5838078e36cf38b85af677262/LICENSE). Its source/provenance/owner/update policy are recorded in dependencies/manifest.json. No action source is copied into this repository.

Installed compiler standard libraries, SDKs, Git, CMake and hosted runner images are toolchain/platform components rather than adopted source packages. Record actual versions in validation evidence.

QHWI, Dear ImGui, JSON libraries and neural providers remain candidates. Their versions, licenses and notices will be assessed when selected.

## Dear ImGui and Tracy

Dear ImGui 1.91.9b (MIT), upstream revision
`f5befd2d29e66809cd1110a152e375a7f1981f06`. Tracy 0.11.1 (BSD-3-Clause),
upstream revision `5d542dc09f3d9378d005092a4ad446bd405f819a`. Immutable
archives are retained under third_party/packages; SHA256 and origin are recorded
in dependencies/manifest.json. Complete license texts are retained in
dependencies/licenses/imgui.txt and dependencies/licenses/tracy.txt. These
dependencies remain private to the viewer/QHWI integration.

## LTC fit data

Copyright (c) 2017 Eric Heitz, Jonathan Dupuy, Stephen Hill and David Neubelt.
Pinned selfshadow/ltc_code commit `31e5e96b54f98f33098f8503003119ba2231a1c6`.
Only generated GGX matrix and amplitude/Fresnel data are linked privately into the
renderer; no upstream fitter or transitive library is compiled. The exact archive
and hash are recorded in dependencies/manifest.json. Complete redistribution terms
are in dependencies/licenses/ltc.txt and third_party/ltc/LICENSE; include these
notices with binary distributions.

Required reference: **Real-Time Polygonal-Light Shading with Linearly Transformed
Cosines**. Eric Heitz, Jonathan Dupuy, Stephen Hill and David Neubelt. ACM
Transactions on Graphics (Proceedings of ACM SIGGRAPH 2016) 35(4), 2016.
https://eheitzresearch.wordpress.com/415-2/

## meshoptimizer

meshoptimizer 1.3, MIT, copyright (c) 2016-2026 Arseny Kapoulkine.
Pinned revision `9e1f07b159d3cb777f1c67ed31fc11fd117986f4`; a minimal unmodified source subset is private to the QHWI adapter. Archive provenance is in dependencies/manifest.json; configure verifies vendored file hashes. Include dependencies/licenses/meshoptimizer.txt with binary distributions. No transitive libraries are required.
