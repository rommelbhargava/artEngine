# ARC-004 — Repository and CMake skeleton

Milestone: M0. Priority: P0. Status: Implemented; local validation is recorded in build-validation.md. Depends on ARC-003.

## Baseline

C++20; CMake 3.24 minimum. Compiler minimums: MSVC 19.30 (VS 2022), GCC 11, Clang 14. These are configuration minimums, not a claim that every compiler/platform has been tested. The Windows VS 2022 preset uses x64. Ninja presets use the compiler/toolchain configured in the environment.

## Repository contracts

Initial targets: art_core, art_diagnostics, art_task_core and art_task_executors. These are explicit INTERFACE scaffold targets with C++20 usage requirements, module-local public include directories and declared lower-level dependencies. They have no runtime implementations yet. Replace them with compiled libraries as each implementation issue lands; preserve public target names and aliases.

ART_ENABLE_ENGINE enables eleven additional library scaffold targets. It does not create a working renderer or application. Optional animation, streaming and neural systems are not mandatory runtime links. QHWI, MCP, importer and application directories contain guides only; real adapter/application targets wait for their respective tickets and validated dependency pins.

No build configuration downloads dependencies. Public headers live in include/art/<module>/; src is private. Tests consume public target usage requirements. There are no global include paths, engine globals or vendor headers. BuildInfo.hpp supplies baseline metadata only.

## Validation scope

The task-only preset compiles a C++20 smoke executable through the standalone task target closure and runs it in CTest. The full preset additionally compiles through all configured engine scaffolds. This verifies configuration, public include propagation and C++20 compiler support; it does not validate task execution, rendering or other runtime functionality.

Catch2 and its unit-test suite remain TEST-001 work. CI and complete forbidden-dependency/private-header enforcement remain TEST-002 work. The original package-validation.md describes the documentation archive before this scaffold; build-validation.md covers this delivery.

## Commands

From the repository root on Windows with Visual Studio 2022 C++ tools installed:

```powershell
cmake --preset windows-task-only
cmake --build --preset windows-task-only
ctest --preset windows-task-only
cmake --preset windows-full
cmake --build --preset windows-full
ctest --preset windows-full
```

For another platform with Ninja installed, use ninja-task-only or ninja-full. Set toolchain/compiler overrides in your environment or untracked CMakeUserPresets.json.

[Backlog](../../TASKS.md) · [Build validation](../build-validation.md)
