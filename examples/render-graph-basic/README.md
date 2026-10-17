# render-graph-basic

Executable RG-001 architecture proof. It declares an opaque scene pass and a
presentation pass, compiles them into a dependency-ordered plan, and exits with
a failure if the compiler does not produce the expected two-pass order.

Build with `ART_ENABLE_ENGINE=ON`, then run `art_render_graph_basic`.

[Backlog](../../TASKS.md)
