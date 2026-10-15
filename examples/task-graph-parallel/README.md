# task-graph-parallel

Implemented by TG-003. Two branches rendezvous to prove concurrent execution, compute values independently, then a dependent task verifies their sum is 42. Returns nonzero on failure.

With the test dependency cache prepared:

```powershell
cmake --preset windows-task-only
cmake --build --preset windows-task-only --target art_task_graph_parallel
ctest --preset windows-task-only -R '^art.task_graph_parallel$'
```

This target is enabled with BUILD_TESTING. The standalone architecture check also builds this source using only the low-level modules, with no engine source, Catch2 or downloads.

[Executor contract](../../libs/task-executors/README.md) · [Validation](../../docs/thread-pool-validation.md)
