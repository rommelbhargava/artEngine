# TEST-002 validation

Date: 2026-10-14. Toolchain: CMake 3.31.2, MSVC 19.37, Visual Studio 2022 x64.

- Task-only and full configurations pass target/header enforcement, both with testing enabled and with testing disabled.
- art.architecture_policy passes all 22 positive/negative configure fixtures.
- art.task_independence configures, builds and runs the source-subset consumer with no engine/integration/vendor/test-framework sources or dependency downloads.
- Both architecture checks pass through CTest with headless/architecture labels.
- The CI workflow runs source-subset independence before priming Catch2; the regular task-only/full configurations enforce the real target graph automatically.

Validation is focused on the new build-policy tests and standalone consumer; unchanged core/diagnostics behavior remains covered by the TEST-001 suite. This change does not claim a fresh full behavioral-suite run, hosted CI completion, other compiler/OS, GPU execution, or implemented task scheduling. All source changes are validated in an isolated copy before being applied unchanged to D:/git/artEngine.

[Enforcement rules](architecture/enforcement.md) · [Machine-readable module contract](architecture/modules.json)
