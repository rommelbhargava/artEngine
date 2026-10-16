# CMD-001 validation

## Delivered behavior

`art_engine_command` owns a runtime-independent value schema and a headless `CommandProcessor`. It links only `core`, `asset-core` and `scene-core`; its public header has no runtime, renderer, MCP, CLI, editor, importer or transport types.

The schema covers six commands: import intent, entity creation, material-grid creation, camera updates, feature selection and capture requests. Import and capture remain intent records because concrete import and rendering execution belong to replaceable integrations and the future runtime safe point. This gives CLI and MCP adapters one command vocabulary without coupling either adapter to scene internals.

Before `ExecuteTransaction` mutates anything, every command is validated. Invalid IDs, names, dimensions, transforms, parent/entity handles and camera clip ranges return a structured error and leave the transaction untouched. Successfully applied commands create an undo journal. `UndoLast` reverses entity/grid creation, camera state, features, imports and captures; `Replay` executes the same serialized value command again.

The processor is synchronous and externally serialized. A future engine runtime queues `Command` values and invokes it only at a documented safe point.

## Verification

Configured with `cmake --preset windows-full`, then built `art_command_processor_tests` and `art_command_header_checks` in Debug. Focused discovery:

```text
ctest --test-dir out/build/windows-full -C Debug -R "^command\\." --output-on-failure
3/3 tests passed
```

Coverage exercises the shared schema, validation-without-mutation, transaction prevalidation, material-grid creation and undo, camera/feature/capture undo, import replay, and standalone public-header compilation.
