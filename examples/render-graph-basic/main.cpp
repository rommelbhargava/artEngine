#include <art/render-graph/RenderGraph.hpp>

#include <iostream>

int main() {
    art::render_graph::RenderGraph graph;
    const auto swapchain = graph.Import("swapchain");
    const auto color = graph.CreateTransient("scene-color");
    const auto depth = graph.CreateTransient("depth");
    const auto scene = graph.AddPass("opaque-scene", {
        {color, art::render_graph::Access::Write, art::rhi::ResourceState::ColorAttachment},
        {depth, art::render_graph::Access::Write, art::rhi::ResourceState::DepthAttachment}});
    [[maybe_unused]] const auto present = graph.AddPass("present", {
        {color, art::render_graph::Access::Read, art::rhi::ResourceState::CopySource},
        {swapchain, art::render_graph::Access::Write, art::rhi::ResourceState::Present}}, {scene});
    const auto plan = graph.Compile();
    if (!plan) {
        std::cerr << "Render graph compile failed: " << plan.GetError().message << '\n';
        return 1;
    }
    if (plan.Value().passes.size() != 2 || plan.Value().resources.size() != 3 || plan.Value().passes[0].name != "opaque-scene" ||
        plan.Value().passes[1].name != "present") {
        std::cerr << "Render graph plan was not ordered as expected\n";
        return 1;
    }
    art::render_graph::RenderGraph undefined_read;
    const auto transient = undefined_read.CreateTransient("uninitialized");
    [[maybe_unused]] const auto invalid_read = undefined_read.AddPass("invalid-read", {{transient, art::render_graph::Access::Read, art::rhi::ResourceState::ShaderRead}});
    if (undefined_read.Compile()) {
        std::cerr << "Render graph accepted a transient read before write\n";
        return 1;
    }
    art::render_graph::RenderGraph cycle;
    const auto first = cycle.AddPass("first", {});
    const auto second = cycle.AddPass("second", {}, {first});
    if (!cycle.AddDependency(first, second) || cycle.Compile()) {
        std::cerr << "Render graph accepted a cycle\n";
        return 1;
    }
    std::cout << "Render graph compiled " << plan.Value().passes.size() << " passes\n";
    return 0;
}
