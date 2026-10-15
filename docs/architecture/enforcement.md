# Architecture enforcement — TEST-002

Status: Implemented. [modules.json](modules.json) is the reviewed allowlist for module directories, canonical CMake targets, allowed direct module/external links and required configurations. It elaborates ARC-002; changing it requires updating the contract/ADR and relevant tests together.

## Configure-time target checks

The root calls art_validate_architecture after all subdirectories have declared targets. The check reads actual LINK_LIBRARIES and INTERFACE_LINK_LIBRARIES properties. It resolves aliases, traverses helper targets and rejects forbidden edges at every step; PRIVATE links remain visible. Repeated nodes are tracked and cycles are rejected.

Every configured production target under libs/, engine/, integrations/ or apps/ must belong to a registered module. Required low-level targets must exist; engine targets must be absent from task-only mode and present in full mode. Registered targets must be defined in their declared directory. Optional adapter/application entries are permissions, not claims that those targets exist.

Production links must use known targets or an explicitly declared platform/external target. Raw library paths/flags and undeclared vendors are rejected. Runtime modules cannot link Catch2 through an alias/helper. Approved external names are checked after alias resolution; imports declared within a module are still external, not first-party code. Imported platform targets must be globally visible (Threads uses REQUIRED GLOBAL). External declarations must also follow the independent dependency manifest/license policy.

LINK_ONLY, BUILD_INTERFACE and INSTALL_INTERFACE wrappers are inspected. Other link/include generator expressions fail closed with an actionable error instead of being silently ignored; use explicit CMake branches or extend the checker and rejection fixtures before introducing new expressions. Configure-time CMake branches are checked for the active toolchain/configuration, so platform CI coverage is still needed.

Direct include directories must stay within the module's public include/ tree. Its own src/ tree is permitted only privately, never as an exported include root. Foreign or broad include roots are rejected. A text report of configured module interfaces is written to the build directory as architecture-targets.txt.

## Header checks

All first-party C++ source/header files are scanned, excluding out/, build/, .git/ and .dependency-cache/. Literal includes are checked for another module's src/ access, undeclared art/<module>/ dependencies and restricted external prefixes. Block comments and line-comment examples are excluded from include matching. Macro-based includes fail closed.

Catch2 headers are allowed only in tests/. Backend header exceptions must be explicitly reviewed when an adapter is adopted; current QHWI/Vulkan/D3D prefixes are unapproved. Standard-library headers remain available.

These checks enforce reviewed build/header conventions. They do not implement a complete C++ preprocessor, resolve every possible symlink/compiler search rule, or provide a security boundary against deliberately obscured build scripts. Keep generated/vendor code under the excluded build/cache trees, not production source directories. Review atypical generated headers and platform conditions explicitly.

## Independent task-target proof

art.task_independence copies only core, diagnostics, task-core and task-executors plus minimal CMake/architecture metadata into a separate source tree. It builds and runs a small executable linked only to art_task_executors. The copy contains no engine, integrations, dependency manifest/cache, Catch2 or graphics source.

This proves the public task-target closure can be built/reused independently. TG-001 extends the consumer with real graph construction and compilation. TG-003 uses the parallel example as the subset consumer, proving concurrent branches and dependency ordering without engine sources.

CI runs this source-subset check before downloading even the test framework. It also runs architecture tests in the regular headless suites.

## Rejection evidence

art.architecture_policy configures 22 synthetic projects. Passing cases cover a legal lower dependency, aliases, LINK_ONLY and own-private includes/comments. Failing cases cover direct/alias/helper-chain/private-wrapper upward links, target cycles, raw external libraries, unsupported conditions, cross-module private/logical/public headers, exported private/foreign include roots, framework headers in production, unregistered modules, macro includes, approved-name alias spoofing and undeclared imports created inside module directories.

[Validation](../architecture-validation.md) · [ARC-002](ARC-002-module-boundaries.md) · [Backlog](../../TASKS.md)
