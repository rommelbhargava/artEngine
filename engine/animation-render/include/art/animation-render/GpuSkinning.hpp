#pragma once
#include <art/animation/Animation.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <art/core/Result.hpp>
#include <array>
#include <span>
#include <vector>
namespace art::animation_render {
struct Vertex { art::scene::Vec3 position{}; std::array<float,4> weights{1,0,0,0}; std::array<std::uint32_t,4> joints{}; };
inline art::scene::Vec3 SkinCpu(const Vertex& vertex, std::span<const art::scene::Transform> joints) {
    art::scene::Vec3 result{};
    for (std::size_t i=0;i<4;++i) if (vertex.weights[i]>0.0F && vertex.joints[i]<joints.size()) {
        const auto& t=joints[vertex.joints[i]]; result.x += (vertex.position.x*t.scale.x+t.translation.x)*vertex.weights[i]; result.y += (vertex.position.y*t.scale.y+t.translation.y)*vertex.weights[i]; result.z += (vertex.position.z*t.scale.z+t.translation.z)*vertex.weights[i];
    }
    return result;
}
struct SkinningPlan { art::render_graph::RenderGraph graph; art::render_graph::ResourceId input=0, joint_palette=0, previous_palette=0, output=0; };
inline art::Result<SkinningPlan> BuildPlan() {
    SkinningPlan plan; plan.input=plan.graph.Import("skinning-vertices"); plan.joint_palette=plan.graph.Import("joint-palette"); plan.previous_palette=plan.graph.Import("previous-joint-palette"); plan.output=plan.graph.CreateTransient("skinned-vertices");
    (void)plan.graph.AddPass("GPU skinning",{{plan.input,art::render_graph::Access::Read,art::rhi::ResourceState::ShaderRead},{plan.joint_palette,art::render_graph::Access::Read,art::rhi::ResourceState::ShaderRead},{plan.previous_palette,art::render_graph::Access::Read,art::rhi::ResourceState::ShaderRead},{plan.output,art::render_graph::Access::Write,art::rhi::ResourceState::ShaderWrite}});
    return art::Result<SkinningPlan>::Success(std::move(plan));
}
} // namespace art::animation_render
