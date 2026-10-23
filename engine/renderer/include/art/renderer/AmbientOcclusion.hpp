#pragma once
#include <art/core/Result.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace art::renderer {
enum class AmbientOcclusionMode : std::uint8_t { Off, Ssao, Gtao };
struct AmbientOcclusionHistoryKey {
    AmbientOcclusionMode mode=AmbientOcclusionMode::Off;
    float radius=0.06f, strength=1.f;
    std::uint64_t scene_revision=0;
    std::array<float,16> camera{};
    bool enabled=false;
};
[[nodiscard]] inline bool NeedsAmbientOcclusionHistoryReset(const AmbientOcclusionHistoryKey& previous,
                                                             const AmbientOcclusionHistoryKey& current,
                                                             bool valid) noexcept {
    if(!valid || !current.enabled || previous.mode!=current.mode ||
       previous.radius!=current.radius || previous.strength!=current.strength ||
       previous.scene_revision!=current.scene_revision) return true;
    float travel=0.f; for(unsigned i=0;i<3;++i){const float d=current.camera[i]-previous.camera[i];travel+=d*d;}
    float facing=0.f; for(unsigned i=0;i<3;++i) facing+=current.camera[12+i]*previous.camera[12+i];
    return std::sqrt(travel)>std::max(.15f,current.radius*2.f) || facing<.95f;
}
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
    (void)graph.AddPass("Depth prepass",{{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment},
        {linear,render_graph::Access::Write,rhi::ResourceState::ColorAttachment}});
    const char* name=mode==AmbientOcclusionMode::Off?"AO neutral":mode==AmbientOcclusionMode::Ssao?"SSAO":"GTAO";
    (void)graph.AddPass(name,{{linear,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {output,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
    (void)graph.AddPass("PBR scene",{{output,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    return graph.Compile();
}
} // namespace art::renderer
