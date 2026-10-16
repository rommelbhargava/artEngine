# Examples

Status: Task examples and benchmark implemented; graphics examples planned. Examples are small runnable proofs of module reuse, not a second implementation of engine policy.

| Example directory | Target scope | Proof | Backlog |
|---|---|---|---|
| task-graph-basic | core, diagnostics, task-core, sequential executor | Ordered work, cycle/failure diagnostics without graphics | TG-002 |
| task-graph-parallel | generic task stack | Parallel independent branches; cancellation covered by executor tests | TG-003 |
| asset-registry-basic | asset-core | CPU asset registration, dependency readiness, loading and inspection without graphics | ASSET-001 |
| rhi-triangle | rhi plus injected adapter | Presentation, resize, teardown and capability reporting | QHWI-002 |
| render-graph-basic | render-graph, memory, RHI | Explicit producer/consumer accesses and barriers | RG-002 |
| scene-material-grid | runtime, commands, renderer, importer | glTF and configurable PBR matrix with feature switching | DEMO-001 |

Future headless scene manipulation and CPU neural inference examples enforce independent reuse. Each example must document build options, input fixtures, expected output and failures. Graphics examples skip explicitly on unavailable hardware. Application hosts own runtime/device lifetime; libraries retain policy. The basic/parallel task examples, task-benchmark, and asset-registry-basic have source and build targets.

[Backlog](../TASKS.md) · [Root](../README.md)

[Task benchmark](task-benchmark/README.md): TG-004 fixed CPU graphs, tracing overhead and throughput.
