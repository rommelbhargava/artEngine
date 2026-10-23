#include <art/render-graph/RenderGraph.hpp>

#include <sstream>

namespace art::render_graph {
namespace {
const char* StateName(rhi::ResourceState state) {
    switch (state) {
    case rhi::ResourceState::Undefined: return "Undefined";
    case rhi::ResourceState::CopySource: return "CopySource";
    case rhi::ResourceState::CopyDestination: return "CopyDestination";
    case rhi::ResourceState::ShaderRead: return "ShaderRead";
    case rhi::ResourceState::ShaderWrite: return "ShaderWrite";
    case rhi::ResourceState::Vertex: return "Vertex";
    case rhi::ResourceState::Index: return "Index";
    case rhi::ResourceState::Uniform: return "Uniform";
    case rhi::ResourceState::ColorAttachment: return "ColorAttachment";
    case rhi::ResourceState::DepthAttachment: return "DepthAttachment";
    case rhi::ResourceState::Present: return "Present";
    }
    return "Unknown";
}
}

std::string Describe(const ExecutionPlan& plan) {
    std::ostringstream output;
    output << "resources " << plan.resources.size() << '\n';
    for (const auto& resource : plan.resources) {
        output << "resource " << resource.id << " " << resource.name << " "
               << (resource.imported ? "imported" : "transient")
               << " lifetime=" << resource.first_pass << "-" << resource.last_pass;
        if (resource.buffer) output << " buffer=" << resource.buffer->size_bytes;
        if (resource.texture) output << " texture=" << resource.texture->width << 'x' << resource.texture->height << " mips=" << resource.texture->mip_levels;
        output << '\n';
    }
    output << "passes " << plan.passes.size() << '\n';
    for (const auto& pass : plan.passes) {
        output << "pass " << pass.id << " " << pass.name << " after=";
        for (const auto dependency : pass.dependencies) output << dependency << ',';
        output << " uses=";
        for (const auto& use : pass.uses) output << use.resource << ':' << StateName(use.state) << ',';
        output << '\n';
    }
    return output.str();
}
} // namespace art::render_graph
