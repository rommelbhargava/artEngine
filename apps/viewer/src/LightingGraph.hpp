#pragma once
#include <art/renderer/LightingExecution.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <cstdlib>
#include <string_view>
namespace art::viewer {
inline qhwi_adapter::PbrGraphRecorder MakeLightingGraphRecorder(render_graph::ExecutionPlan plan) {
    // Diagnostic comparison only; normal viewer runs always use the shared executor.
    if(const char* setting=std::getenv("ART_GRAPH_EXECUTOR");setting&&std::string_view(setting)=="0")return {};
    return [plan=std::move(plan)](rhi::ICommandList& commands,const qhwi_adapter::PbrFrameResources& resources,
        const qhwi_adapter::PbrPassRecorder& recordPass)->Result<void> {
        const renderer::LightingFrameResources bound{resources.local_lights,resources.lighting_constants,resources.cluster_lists,
            resources.color,resources.depth,resources.shadow};
        return renderer::RecordLightingPlan(plan,commands,bound,[&](renderer::LightingPass pass)->Result<void> {
            using qhwi_adapter::PbrFramePass;
            switch(pass) {
            case renderer::LightingPass::ClusterAssignment:return recordPass(PbrFramePass::ClusterAssignment);
            case renderer::LightingPass::DirectionalShadow:return recordPass(PbrFramePass::DirectionalShadow);
            case renderer::LightingPass::Scene:return recordPass(PbrFramePass::Scene);
            }
            return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Unknown renderer lighting pass"});
        });
    };
}
}
