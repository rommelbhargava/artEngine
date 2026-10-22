#pragma once
#include <art/core/Result.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <cstdint>
namespace art::renderer {
enum class AmbientOcclusionMode : std::uint8_t { Off, Ssao, Gtao };
struct AmbientOcclusionSupport { bool ssao=true,gtao=true; };
[[nodiscard]] inline Result<AmbientOcclusionMode> ResolveAmbientOcclusion(AmbientOcclusionMode requested,AmbientOcclusionSupport support={},bool allowFallback=true) {
    const bool supported=requested==AmbientOcclusionMode::Off||(requested==AmbientOcclusionMode::Ssao&&support.ssao)||(requested==AmbientOcclusionMode::Gtao&&support.gtao);
    if(supported)return Result<AmbientOcclusionMode>::Success(requested);
    if(allowFallback)return Result<AmbientOcclusionMode>::Success(AmbientOcclusionMode::Off);
    return Result<AmbientOcclusionMode>::Failure(Error{ErrorCode::Unsupported,"Requested ambient-occlusion technique is unavailable"});
}
[[nodiscard]] inline Result<render_graph::ExecutionPlan> BuildAmbientOcclusionPlan(AmbientOcclusionMode mode,AmbientOcclusionSupport support={}) {
    auto resolved=ResolveAmbientOcclusion(mode,support,false);if(!resolved)return Result<render_graph::ExecutionPlan>::Failure(resolved.GetError());
    render_graph::RenderGraph graph;const auto color=graph.Import("viewer-color"),depth=graph.Import("viewer-depth");
    const auto linear=graph.Import("scene-linear-depth"),output=graph.CreateTransient("ambient-occlusion");
    const auto raw=graph.CreateTransient("ambient-occlusion-raw");
    const auto spatial=graph.CreateTransient("ambient-occlusion-spatial");
    (void)graph.AddPass("Depth prepass",{{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment},
        {linear,render_graph::Access::Write,rhi::ResourceState::ColorAttachment}});
    const char* name=mode==AmbientOcclusionMode::Off?"AO neutral":mode==AmbientOcclusionMode::Ssao?"SSAO":"GTAO";
    (void)graph.AddPass(name,{{linear,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {raw,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
    (void)graph.AddPass("AO filter",{{linear,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {raw,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{spatial,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
    (void)graph.AddPass("AO temporal",{{linear,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {spatial,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{output,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
    (void)graph.AddPass("PBR scene",{{output,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    return graph.Compile();
}
} // namespace art::renderer
