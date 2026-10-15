# TEST-001 validation

Date: 2026-10-14. Toolchain: CMake 3.31.2, MSVC 19.37, Visual Studio 2022 x64.

Catch2 3.16.0 release tag resolves to commit 317ac1ed4c0bb6e6b91eafc817e05c488feffcb3. The official codeload archive SHA256 is 4f5be6862411b13785213aefe0581380412792bce78bc973ead4983f62b6361d. Upstream CMake version metadata and BSL-1.0 license were inspected; the license is retained unchanged.

## Evidence

- Task-only Debug: 14/14 CTest cases pass after automatic Catch2 discovery.
- Task-only Release: 14/14 cases pass, including Release VERIFY behavior.
- The intentional-failure probe returns Catch2 assertion-failure exit code 42 and writes a JUnit report with one failure; its verifying CTest wrapper passes.
- A fresh full-engine scaffold with BUILD_TESTING=OFF builds without a Catch2 cache/vendor extraction.
- PrimeDependencies downloads the real pinned archive and verifies its hash; subsequent test-enabled configuration uses the prepared cache with downloads disabled.
- Current production targets do not link Catch2. First-party core/diagnostics public headers still compile independently.
- Default presets/CI select headless; the GPU preset is a separate label selection with empty-selection failure, and its self-hosted CI lane is manual opt-in.

Checks run in an isolated source copy before the identical tracked changes are applied to D:/git/artEngine. Only MSVC/Windows is claimed validated. No real GPU cases/device/runner, race detector, or new hosted CI execution is claimed by these local results. TEST-002 remains the automated architecture enforcement work.

[Run instructions](../tests/README.md) · [Manifest](../dependencies/manifest.json)
