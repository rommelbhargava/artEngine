#pragma once
#include <art/render-graph/RenderGraph.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace art::renderer {
// Fixed-capacity lists store count followed by ascending light IDs. A count above
// capacity means the consumer must evaluate all lights, never a truncated list.
struct ClusterGrid {
    std::uint32_t columns=16,rows=9,slices=24,capacity=16;
};
inline Result<std::uint64_t> ClusterListBytes(ClusterGrid grid) {
    const auto cells=std::uint64_t(grid.columns)*grid.rows*grid.slices;
    const auto bytes=cells*(std::uint64_t(grid.capacity)+1)*sizeof(std::uint32_t);
    if(!grid.columns||grid.columns>128||!grid.rows||grid.rows>128||!grid.slices||grid.slices>64||
       !grid.capacity||grid.capacity>64||bytes>64ull*1024*1024)
        return Result<std::uint64_t>::Failure(Error{ErrorCode::InvalidArgument,"Invalid cluster grid or list budget"});
    return Result<std::uint64_t>::Success(bytes);
}
struct ClusterBounds {std::array<float,3> minimum{},maximum{};};
// Reference geometry for the viewer's perspective projection (vertical tan=0.75).
// Requires validated grid and finite 0 < near < far, aspect > 0.
// X/Y enumerate screen cells left-to-right/top-to-bottom; Z is logarithmic depth.
inline ClusterBounds ClusterCellBounds(ClusterGrid grid,std::uint32_t x,std::uint32_t y,std::uint32_t z,
    float aspect,float nearPlane,float farPlane) {
    const float lo=nearPlane*std::pow(farPlane/nearPlane,float(z)/grid.slices);
    const float hi=nearPlane*std::pow(farPlane/nearPlane,float(z+1)/grid.slices);
    const float left=(2.f*x/grid.columns-1)*.75f*aspect;
    const float right=(2.f*(x+1)/grid.columns-1)*.75f*aspect;
    const float top=(1-2.f*y/grid.rows)*.75f;
    const float bottom=(1-2.f*(y+1)/grid.rows)*.75f;
    return {{std::min(left*lo,left*hi),std::min(bottom*lo,bottom*hi),lo},
            {std::max(right*lo,right*hi),std::max(top*lo,top*hi),hi}};
}
inline bool ClusterSphereIntersects(const ClusterBounds& box,std::array<float,3> center,float radius) {
    float distanceSquared=0;
    for(unsigned d=0;d<3;++d) {
        const float delta=center[d]-std::clamp(center[d],box.minimum[d],box.maximum[d]);
        distanceSquared+=delta*delta;
    }
    // Conservative tolerance shared with the GPU assignment kernel.
    return distanceSquared<=radius*radius+1e-5f*std::max(radius*radius,box.maximum[2]*box.maximum[2]);
}
inline Result<render_graph::ExecutionPlan> BuildClusteredLightingPlan(bool shadows,ClusterGrid grid={},bool environment=false,bool depthPrepass=false) {
    auto bytes=ClusterListBytes(grid);
    if(!bytes)return Result<render_graph::ExecutionPlan>::Failure(bytes.GetError());
    render_graph::RenderGraph graph;
    const auto color=graph.Import("viewer-color"),sceneDepth=graph.Import("viewer-depth");
    const auto lights=graph.Import("local-lights"),camera=graph.Import("lighting-constants");
    const auto lists=graph.CreateTransientBuffer("cluster-light-lists",{bytes.Value(),rhi::BufferUsage::Storage,rhi::MemoryType::DeviceLocal});
    (void)graph.AddPass("Cluster assignment",{{camera,render_graph::Access::Read,rhi::ResourceState::Uniform},
        {lights,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {lists,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
    std::vector<render_graph::ResourceUse> uses{
        {camera,render_graph::Access::Read,rhi::ResourceState::Uniform},
        {lights,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {lists,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
        {color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment},
        {sceneDepth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}};
    if(shadows) {
        const auto shadow=graph.Import("directional-shadow-depth");
        (void)graph.AddPass("Directional shadow",{{shadow,render_graph::Access::Write,rhi::ResourceState::DepthAttachment}});
        uses.push_back({shadow,render_graph::Access::Read,rhi::ResourceState::ShaderRead});
    }
    if(environment)for(const char* name:{"environment-diffuse","environment-specular","environment-brdf"})
        uses.push_back({graph.Import(name),render_graph::Access::Read,rhi::ResourceState::ShaderRead});
    if(depthPrepass) {
        const auto linearDepth=graph.Import("scene-linear-depth");
        (void)graph.AddPass("Depth prepass",{{sceneDepth,render_graph::Access::Write,rhi::ResourceState::DepthAttachment},
            {linearDepth,render_graph::Access::Write,rhi::ResourceState::ColorAttachment}});
        const auto ambient=graph.Import("ambient-occlusion");
        const auto rawAmbient=graph.Import("ambient-occlusion-raw");
        const auto spatialAmbient=graph.Import("ambient-occlusion-spatial");
        (void)graph.AddPass("Ambient occlusion",{{linearDepth,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
            {camera,render_graph::Access::Read,rhi::ResourceState::Uniform},
            {rawAmbient,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
        (void)graph.AddPass("AO filter",{{linearDepth,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
            {camera,render_graph::Access::Read,rhi::ResourceState::Uniform},
            {rawAmbient,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
            {spatialAmbient,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
        (void)graph.AddPass("AO temporal",{{linearDepth,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
            {camera,render_graph::Access::Read,rhi::ResourceState::Uniform},
            {spatialAmbient,render_graph::Access::Read,rhi::ResourceState::ShaderRead},
            {ambient,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});
        uses.push_back({linearDepth,render_graph::Access::Read,rhi::ResourceState::ShaderRead});
        uses.push_back({ambient,render_graph::Access::Read,rhi::ResourceState::ShaderRead});
    }
    (void)graph.AddPass("PBR scene",std::move(uses));
    return graph.Compile();
}
} // namespace art::renderer
