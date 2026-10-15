# task-graph-basic

Implemented by TG-002. The example initializes a value, prepares it, consumes it through a dependent task and verifies cleanup resets it. It returns nonzero on failure.

From the repository root after preparing the test dependency cache:

```powershell
cmake --preset windows-task-only
cmake --build --preset windows-task-only --target art_task_graph_basic
ctest --preset windows-task-only -R '^art.task_graph_basic$'
```

The target is available with BUILD_TESTING enabled. The architecture independence test also copies this source and the four low-level modules into a standalone build that requires no Catch2 cache or engine sources.

[Executor contract](../../libs/task-executors/README.md) · [Validation](../../docs/sequential-executor-validation.md) · [Backlog](../../TASKS.md)
