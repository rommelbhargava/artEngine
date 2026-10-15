# DEP-001 validation

Date: 2026-10-14. CMake 3.31.2, MSVC 19.37, Visual Studio 2022 x64.

- Standalone dependency validator passes: zero adopted source libraries, one pinned CI action.
- Task-only Debug configure/build/CTest: 4/4 pass.
- Full Debug configure/build/CTest: 5/5 pass.
- Synthetic policy tests accept a complete declaration and reject floating releases, malformed SHA256, invalid license paths, insecure URLs, duplicate entries, unpinned workflow actions and direct downloads outside the loader.
- Offline loader tests accept a matching local cache artifact, reject a corrupt artifact/cache miss, and skip an undeclared dependency when its configuration is disabled. No fixture requests the network.
- Metadata/build-path checks run at configure time; the GitHub workflow repeats validation and both build configurations on pushes/PRs.

The CI checkout commit was resolved from the official actions/checkout v4.4.0 tag and its pinned MIT license inspected. The workflow itself is newly added; local results above do not claim a completed hosted run. Library network download/extraction is not claimed validated against a real dependency; the source manifest remains empty. TEST-001 will select the first test library with retained notices.

[Policy and offline instructions](../dependencies/README.md)
