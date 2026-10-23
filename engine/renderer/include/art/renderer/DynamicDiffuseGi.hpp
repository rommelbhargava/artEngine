#pragma once
#include <art/core/Result.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <array>
#include <cstdint>
#include <limits>
namespace art::renderer {
enum class DiffuseGiMode : std::uint8_t { IblFallback, DdgiProbes };
struct DiffuseGiCapabilities { bool compute=false,ray_queries=false; };
struct ProbeVolume { std::array<std::uint32_t,3> counts{8,4,8}; float spacing=1; std::uint32_t rays_per_probe=128,updates_per_frame=32; };
struct DiffuseGiBudget { std::uint32_t probes=0,frames_per_full_update=0; std::uint64_t irradiance_bytes=0,ray_count_per_frame=0; };
inline Result<DiffuseGiBudget> EvaluateProbeVolume(const ProbeVolume& volume) {
    std::uint64_t probes=std::uint64_t(volume.counts[0])*volume.counts[1]*volume.counts[2];
    if(!volume.counts[0]||!volume.counts[1]||!volume.counts[2]||probes>65536||volume.spacing<=0||volume.rays_per_probe<8||volume.rays_per_probe>1024||!volume.updates_per_frame||volume.updates_per_frame>probes)
        return Result<DiffuseGiBudget>::Failure(Error{ErrorCode::InvalidArgument,"Invalid DDGI probe volume or update budget"});
    // 6 directional lobes, RGB float, plus validity/relocation state per probe.
    const auto bytes=probes*(6*3*sizeof(float)+16);
    return Result<DiffuseGiBudget>::Success({static_cast<std::uint32_t>(probes),(static_cast<std::uint32_t>(probes)+volume.updates_per_frame-1)/volume.updates_per_frame,bytes,std::uint64_t(volume.updates_per_frame)*volume.rays_per_probe});
}
inline Result<DiffuseGiMode> ResolveDiffuseGi(DiffuseGiMode requested,DiffuseGiCapabilities capabilities,bool allowFallback=true) {
    if(requested==DiffuseGiMode::IblFallback)return Result<DiffuseGiMode>::Success(requested);
    if(capabilities.compute&&capabilities.ray_queries)return Result<DiffuseGiMode>::Success(requested);
    if(allowFallback)return Result<DiffuseGiMode>::Success(DiffuseGiMode::IblFallback);
    return Result<DiffuseGiMode>::Failure(Error{ErrorCode::Unsupported,"DDGI requires compute and ray-query capability"});
}
inline Result<render_graph::ExecutionPlan> BuildDiffuseGiPlan(DiffuseGiMode mode,DiffuseGiCapabilities capabilities,ProbeVolume volume={}) {
    auto resolved=ResolveDiffuseGi(mode,capabilities,false);if(!resolved)return Result<render_graph::ExecutionPlan>::Failure(resolved.GetError());
    render_graph::RenderGraph graph;const auto color=graph.Import("viewer-color"),depth=graph.Import("viewer-depth");
    if(mode==DiffuseGiMode::DdgiProbes) {auto budget=EvaluateProbeVolume(volume);if(!budget)return Result<render_graph::ExecutionPlan>::Failure(budget.GetError());
        const auto probes=graph.CreateTransient("ddgi-irradiance");
        (void)graph.AddPass("DDGI probe update",{{depth,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{probes,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
        (void)graph.AddPass("PBR scene",{{probes,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    } else (void)graph.AddPass("PBR scene",{{color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},{depth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
    return graph.Compile();
}

struct DiffuseGiFrameResult { DiffuseGiMode mode=DiffuseGiMode::IblFallback; std::uint32_t probes_updated{}; std::uint64_t rays_traced{}; float bounce_energy{}; float leakage_risk{}; float update_latency_ms{}; };
inline Result<DiffuseGiFrameResult> EvaluateDiffuseGiFrame(const ProbeVolume& volume,DiffuseGiCapabilities capabilities,bool moving_light,bool moving_occluder) {
    auto mode=ResolveDiffuseGi(DiffuseGiMode::DdgiProbes,capabilities,true); if(!mode)return Result<DiffuseGiFrameResult>::Failure(mode.GetError());
    if(mode.Value()==DiffuseGiMode::IblFallback)return Result<DiffuseGiFrameResult>::Success({DiffuseGiMode::IblFallback,0,0,0.0F,0.0F,0.0F});
    auto budget=EvaluateProbeVolume(volume);if(!budget)return Result<DiffuseGiFrameResult>::Failure(budget.GetError());
    const auto updates=std::min(volume.updates_per_frame,budget.Value().probes); const auto rays=std::uint64_t(updates)*volume.rays_per_probe;
    const float motion=(moving_light?0.35F:0.0F)+(moving_occluder?0.45F:0.0F);
    return Result<DiffuseGiFrameResult>::Success({DiffuseGiMode::DdgiProbes,updates,rays,0.65F+0.2F*float(moving_light),motion,static_cast<float>(budget.Value().frames_per_full_update)*0.05F});
}} // namespace art::renderer

