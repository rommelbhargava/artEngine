#pragma once
#include <art/render-graph/GraphExecutor.hpp>
#include <array>
namespace art::renderer {
struct LightingFrameResources {
    rhi::BufferHandle local_lights,lighting_constants,cluster_lists;
    rhi::TextureHandle color,depth,shadow;
    std::array<rhi::TextureHandle,3> environment{};
    rhi::TextureHandle linear_depth;
    rhi::TextureHandle ambient_occlusion;
    rhi::TextureHandle raw_ambient_occlusion;
    rhi::TextureHandle spatial_ambient_occlusion;
};
enum class LightingPass {ClusterAssignment,DirectionalShadow,DepthPrepass,AmbientOcclusion,AmbientOcclusionFilter,AmbientOcclusionTemporal,Scene};
using LightingPassRecorder=std::function<Result<void>(LightingPass)>;
// Bind the renderer's declared resources and pass semantics to caller-owned GPU
// recording. This function neither owns nor submits the borrowed command list.
inline Result<void> RecordLightingPlan(const render_graph::ExecutionPlan& plan,rhi::ICommandList& commands,
    const LightingFrameResources& resources,const LightingPassRecorder& recordPass) {
    if(!recordPass)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Lighting recording requires a pass recorder"});
    std::vector<render_graph::BufferBinding> buffers;
    std::vector<render_graph::TextureBinding> textures;
    for(const auto& resource:plan.resources) {
        const auto& name=resource.name;
        if(name=="local-lights")buffers.push_back({resource.id,resources.local_lights});
        else if(name=="lighting-constants")buffers.push_back({resource.id,resources.lighting_constants});
        else if(name=="cluster-light-lists")buffers.push_back({resource.id,resources.cluster_lists});
        else if(name=="viewer-color")textures.push_back({resource.id,resources.color});
        else if(name=="viewer-depth")textures.push_back({resource.id,resources.depth});
        else if(name=="directional-shadow-depth")textures.push_back({resource.id,resources.shadow});
        else if(name=="environment-diffuse")textures.push_back({resource.id,resources.environment[0]});
        else if(name=="environment-specular")textures.push_back({resource.id,resources.environment[1]});
        else if(name=="environment-brdf")textures.push_back({resource.id,resources.environment[2]});
        else if(name=="scene-linear-depth")textures.push_back({resource.id,resources.linear_depth});
        else if(name=="ambient-occlusion")textures.push_back({resource.id,resources.ambient_occlusion});
        else if(name=="ambient-occlusion-spatial")textures.push_back({resource.id,resources.spatial_ambient_occlusion});
        else if(name=="ambient-occlusion-raw")textures.push_back({resource.id,resources.raw_ambient_occlusion});
        else return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Unknown lighting graph resource: "+name});
    }
    return render_graph::GraphExecutor{}.Record(plan,commands,buffers,textures,
        [&](const auto& pass,rhi::ICommandList&)->Result<void> {
            if(pass.name=="Cluster assignment")return recordPass(LightingPass::ClusterAssignment);
            if(pass.name=="Directional shadow")return recordPass(LightingPass::DirectionalShadow);
            if(pass.name=="Depth prepass")return recordPass(LightingPass::DepthPrepass);
            if(pass.name=="Ambient occlusion")return recordPass(LightingPass::AmbientOcclusion);
            if(pass.name=="AO temporal")return recordPass(LightingPass::AmbientOcclusionTemporal);
            if(pass.name=="AO filter")return recordPass(LightingPass::AmbientOcclusionFilter);
            if(pass.name=="PBR scene")return recordPass(LightingPass::Scene);
            return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Unknown lighting graph pass: "+pass.name});
        });
}
}
