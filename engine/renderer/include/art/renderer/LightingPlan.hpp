#pragma once
#include <art/render-graph/RenderGraph.hpp>
namespace art::renderer {
// Imported GPU textures remain owned by the selected backend. The renderer owns
// pass ordering and resource access declarations.
inline Result<render_graph::ExecutionPlan> BuildDirectionalLightingPlan(bool shadows) {
    render_graph::RenderGraph graph;
    const auto color=graph.Import("viewer-color");
    const auto sceneDepth=graph.Import("viewer-depth");
    if(shadows) {
        const auto depth=graph.Import("directional-shadow-depth");
        (void)graph.AddPass("Directional shadow",{{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
        (void)graph.AddPass("PBR scene",{{depth,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
                                     {color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},
                                     {sceneDepth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    } else (void)graph.AddPass("PBR scene",{{color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},
                                     {sceneDepth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    return graph.Compile();
}
}
