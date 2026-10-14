# Examples

Status: Planned. Examples are small runnable proofs of module reuse, not a second implementation of engine policy.

| Example directory | Target scope | Proof | Backlog |
|---|---|---|---|
| task-graph-basic | core, diagnostics, task-core, sequential executor | Ordered work, cycle/failure diagnostics without graphics | TG-002 |
| task-graph-parallel | generic task stack | Parallel independent branches and cancellation | TG-003 |
| rhi-triangle | rhi plus injected adapter | Presentation, resize, teardown and capability reporting | QHWI-002 |
| render-graph-basic | render-graph, memory, RHI | Explicit producer/consumer accesses and barriers | RG-002 |
| scene-material-grid | runtime, commands, renderer, importer | glTF and configurable PBR matrix with feature switching | DEMO-001 |

Future standalone asset inspection, headless scene manipulation and CPU neural inference examples enforce independent reuse. Each example must document build options, input fixtures, expected output and failures. Graphics examples skip explicitly on unavailable hardware. Application hosts own runtime/device lifetime; libraries retain policy. No example source exists yet.

[Backlog](../TASKS.md) · [Root](../README.md)
