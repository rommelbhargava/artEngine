# ARC-004 build validation

Validated locally on 2026-10-13 using CMake 3.31.2, Visual Studio 2022 / MSVC 19.37.32824.0, x64, Windows SDK 10.0.22621.0 and Debug configuration.

| Configuration | Configure | Build | CTest |
|---|---|---|---|
| windows-task-only | Pass | Pass | 1/1 pass |
| windows-full | Pass | Pass | 2/2 pass |

The task-only configuration contains core, diagnostics, task-core and task-executors scaffolds. Full adds eleven engine infrastructure/feature scaffolds. All production targets are INTERFACE targets; smoke executables compile through their public usage requirements. No graphics library or external package is downloaded.

The commands are in ARC-004. Ninja/Clang/GCC configurations are provided or permitted by the baseline but have not been exercised locally. Tests verify build wiring and C++20 compiler support, not task execution, graphics, memory management or command functionality. Catch2 setup and full automated architecture checks remain TEST-001/TEST-002 work.

Deployment validation in the requested D:\git\artEngine directory is performed after copying the source scaffold; build outputs are not copied.

Historical note: the INTERFACE-only state above describes ARC-004. CORE-001 subsequently replaces art_core with a compiled library and adds behavioral/header checks; see [core validation](core-validation.md).
