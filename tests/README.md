# Tests

Status: Planned implementation. Catch2 is proposed in [ADR-007](../docs/adr/ADR-007-testing-framework.md); exact release is pending TEST-001. Tests may depend on their subject's public API and test-only fixtures. Production targets must never depend on tests or Catch2.

## Test tiers

| Tier | Required evidence |
|---|---|
| Unit/headless | Handles/results; DAG validation; task lifecycle/failure/cancellation; asset metadata; hierarchy; command validation |
| Architecture | Task-only build without graphics; no forbidden transitive links or private-header includes; standalone asset/scene/commands/neural clients |
| GPU integration | Upload/readback, fences/retirement, presentation, resource transitions, frame capture, resize/shutdown |
| End-to-end | glTF scene, PBR material grid, command replay, AO switching, CLI/MCP equivalence |
| Performance | Repeatable configs, warmup/sample policy, environment/revision, timing percentiles and memory |

Headless checks run on every change. GPU jobs require recorded hardware/backend/driver configuration; unavailable devices yield explicit skips and cannot count as milestone acceptance. Image checks use documented tolerances and fixtures; avoid assuming bit-identical GPU output. Concurrency tests use controlled latches and race tooling where supported rather than timing guesses.

Fixtures retain source/license metadata. Test runners own resources and guarantee cleanup after failures. Tests assert behavior at boundaries, not incidental implementation shape. See [Definition of Done](../TASKS.md) and TEST-001/TEST-002 for setup and enforcement.

[Root](../README.md)

## Scaffold checks

ARC-004 adds framework-free CTest build-smoke checks for the task-only and full target configurations. These check C++20 and public include propagation; they do not replace behavioral tests or resolve the Catch2 proposal.

CORE-001 adds behavioral checks and independent core-header compilation. See [core validation](../docs/core-validation.md). The tests do not depend on debug assertions, and run in Debug and Release.

CORE-002 adds headless diagnostics concurrency/lifetime checks and independent diagnostics-header compilation; see [diagnostics validation](../docs/diagnostics-validation.md). Concurrency tests use latches, not sleep-based ordering.

DEP-001 adds synthetic manifest rejection and offline archive-cache tests. They require only CMake and never request the network; see [dependency validation](../docs/dependency-validation.md).
