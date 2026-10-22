#pragma once
#include <art/renderer/LightingExecution.hpp>
#include <art/renderer/CascadedShadows.hpp>
#include <art/renderer/LightingResources.hpp>
#include <art/renderer/Ltc.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <cstdlib>
#include <string_view>
namespace art::viewer {
inline qhwi_adapter::PbrShadowPlanner MakeShadowPlanner() {
    if(const char* s=std::getenv("ART_CASCADED_SHADOWS");s&&std::string_view(s)=="0")return {};
    return [](const qhwi_adapter::PbrShadowView& v)->Result<qhwi_adapter::PbrShadowPlan> {
        auto fitted=renderer::FitCascadedShadows({v.camera,v.sun,v.minimum,v.maximum,v.distance,v.lambda,v.blend});
        if(!fitted)return Result<qhwi_adapter::PbrShadowPlan>::Failure(fitted.GetError());
        return Result<qhwi_adapter::PbrShadowPlan>::Success({fitted.Value().rows,fitted.Value().splits});
    };
}
inline qhwi_adapter::PbrLtcTables MakeLtcTables(){const auto t=renderer::GetLtcLookupTables();return {t.matrix,t.amplitude};}
class LightingResourceOwner final:public qhwi_adapter::IPbrResourceOwner {
public:
    renderer::LightingResources owned;
    qhwi_adapter::PbrOwnedBuffers Buffers(std::size_t slot)const noexcept override {const auto b=owned.Buffers(slot);return {b.clusters,b.constants};}
    Result<void> Cancel()override{return owned.Cancel();}
    Result<void> Retire(rhi::FencePoint after)override{return owned.Retire(after);}
    Result<void> Collect()override{return owned.Collect();}
    qhwi_adapter::PbrMemoryStatistics Statistics()const noexcept override {const auto s=owned.Statistics();return {s.live_bytes,s.pending_retirement_bytes,s.live_allocations,s.pending_retirements};}
};
inline qhwi_adapter::PbrResourceFactory MakeLightingResourceFactory(render_graph::ExecutionPlan plan) {
    return [plan=std::move(plan)](rhi::IResourceDevice& device)->Result<std::unique_ptr<qhwi_adapter::IPbrResourceOwner>> {
        auto owner=std::make_unique<LightingResourceOwner>();
        auto initialized=owner->owned.Initialize(device,plan);
        if(!initialized)return Result<std::unique_ptr<qhwi_adapter::IPbrResourceOwner>>::Failure(initialized.GetError());
        return Result<std::unique_ptr<qhwi_adapter::IPbrResourceOwner>>::Success(std::move(owner));
    };
}
inline qhwi_adapter::PbrGraphRecorder MakeLightingGraphRecorder(render_graph::ExecutionPlan plan) {
    // Diagnostic comparison only; normal viewer runs always use the shared executor.
    if(const char* setting=std::getenv("ART_GRAPH_EXECUTOR");setting&&std::string_view(setting)=="0")return {};
    return [plan=std::move(plan)](rhi::ICommandList& commands,const qhwi_adapter::PbrFrameResources& resources,
        const qhwi_adapter::PbrPassRecorder& recordPass)->Result<void> {
        const renderer::LightingFrameResources bound{resources.local_lights,resources.lighting_constants,resources.cluster_lists,
            resources.color,resources.depth,resources.shadow,resources.environment,resources.linear_depth,resources.ambient_occlusion,resources.raw_ambient_occlusion,resources.spatial_ambient_occlusion};
        return renderer::RecordLightingPlan(plan,commands,bound,[&](renderer::LightingPass pass)->Result<void> {
            using qhwi_adapter::PbrFramePass;
            switch(pass) {
            case renderer::LightingPass::ClusterAssignment:return recordPass(PbrFramePass::ClusterAssignment);
            case renderer::LightingPass::DirectionalShadow:return recordPass(PbrFramePass::DirectionalShadow);
            case renderer::LightingPass::DepthPrepass:return recordPass(PbrFramePass::DepthPrepass);
            case renderer::LightingPass::AmbientOcclusion:return recordPass(PbrFramePass::AmbientOcclusion);
            case renderer::LightingPass::AmbientOcclusionFilter:return recordPass(PbrFramePass::AmbientOcclusionFilter);
            case renderer::LightingPass::AmbientOcclusionTemporal:return recordPass(PbrFramePass::AmbientOcclusionTemporal);
            case renderer::LightingPass::Scene:return recordPass(PbrFramePass::Scene);
            }
            return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Unknown renderer lighting pass"});
        });
    };
}
}
