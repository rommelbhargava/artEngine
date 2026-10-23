# animation-render

Status: ANIM-002 optional GPU skinning bridge complete. This target is separate from the graphics-free
`art_animation` library and depends on RHI/render-graph only through its adapter boundary.

`GpuSkinning.hpp` defines a CPU weighted-skinning reference and builds a graph pass with explicit
vertex input, current joint palette, previous joint palette, and skinned output resources. The
previous palette is an intentional graph read so motion-vector consumers can retain prior-frame
skinning data without hidden state. `art_animation_render_check` validates the CPU reference and
compiled graph access contract.
