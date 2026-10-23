#include <art/render-graph/RenderGraph.hpp>
#include <algorithm>
#include <deque>

namespace art::render_graph {
namespace { Error Failure(const char* message) { return Error(ErrorCode::DependencyFailed, message); } }
ResourceId RenderGraph::CreateTransient(std::string name) { resources_.push_back({std::move(name), false, std::nullopt, std::nullopt}); return static_cast<ResourceId>(resources_.size() - 1); }
ResourceId RenderGraph::CreateTransientBuffer(std::string name, rhi::BufferDesc description) { resources_.push_back({std::move(name), false, description, std::nullopt}); return static_cast<ResourceId>(resources_.size() - 1); }
ResourceId RenderGraph::CreateTransientTexture(std::string name, rhi::TextureDesc description) { resources_.push_back({std::move(name), false, std::nullopt, description}); return static_cast<ResourceId>(resources_.size() - 1); }
ResourceId RenderGraph::Import(std::string name) { resources_.push_back({std::move(name), true, std::nullopt, std::nullopt}); return static_cast<ResourceId>(resources_.size() - 1); }
PassId RenderGraph::AddPass(std::string name, std::vector<ResourceUse> uses, std::vector<PassId> after) { passes_.push_back({std::move(name), std::move(uses), std::move(after)}); return static_cast<PassId>(passes_.size() - 1); }
Result<void> RenderGraph::AddDependency(PassId pass, PassId after) {
    if (pass == InvalidPass || after == InvalidPass || pass >= passes_.size() || after >= passes_.size() || pass == after)
        return Result<void>::Failure(Failure("Invalid explicit render-pass dependency"));
    passes_[pass].after.push_back(after);
    return Result<void>::Success();
}
Result<ExecutionPlan> RenderGraph::Compile() const {
    const auto pass_count = passes_.size() - 1;
    std::vector<std::vector<PassId>> edges(passes_.size()); std::vector<std::uint32_t> indegree(passes_.size());
    std::vector<PassId> writer(resources_.size(), InvalidPass);
    for (PassId id = 1; id <= pass_count; ++id) {
        const auto& pass = passes_[id];
        for (const auto prerequisite : pass.after) {
            if (prerequisite == InvalidPass || prerequisite > pass_count || prerequisite == id) return Result<ExecutionPlan>::Failure(Failure("Invalid explicit render-pass dependency"));
            edges[prerequisite].push_back(id); ++indegree[id];
        }
        for (const auto& use : pass.uses) {
            if (use.resource == InvalidResource || use.resource >= resources_.size()) return Result<ExecutionPlan>::Failure(Failure("Render pass references an unknown resource"));
            const auto previous = writer[use.resource];
            if (use.access == Access::Read && previous == InvalidPass && !resources_[use.resource].imported) return Result<ExecutionPlan>::Failure(Failure("Render graph reads a transient resource before it is written"));
            if (previous != InvalidPass && previous != id) { edges[previous].push_back(id); ++indegree[id]; }
            if (use.access == Access::Write) writer[use.resource] = id;
        }
    }
    std::deque<PassId> ready; for (PassId id = 1; id <= pass_count; ++id) if (indegree[id] == 0) ready.push_back(id);
    ExecutionPlan plan;
    while (!ready.empty()) { const auto id = ready.front(); ready.pop_front(); const auto& pass = passes_[id]; std::vector<PassId> dependencies; for (PassId before = 1; before <= pass_count; ++before) if (std::find(edges[before].begin(), edges[before].end(), id) != edges[before].end()) dependencies.push_back(before); plan.passes.push_back({id, pass.name, std::move(dependencies), pass.uses}); for (const auto next : edges[id]) if (--indegree[next] == 0) ready.push_back(next); }
    if (plan.passes.size() != pass_count) return Result<ExecutionPlan>::Failure(Failure("Render graph contains a cycle"));
    for (ResourceId resource = 1; resource < resources_.size(); ++resource) {
        ResourceLifetime lifetime{resource, resources_[resource].name, resources_[resource].imported, resources_[resource].buffer, plan.passes.size(), 0, resources_[resource].texture};
        for (std::size_t pass_index = 0; pass_index < plan.passes.size(); ++pass_index) {
            if (std::any_of(plan.passes[pass_index].uses.begin(), plan.passes[pass_index].uses.end(), [resource](const ResourceUse& use) { return use.resource == resource; })) {
                lifetime.first_pass = std::min(lifetime.first_pass, pass_index);
                lifetime.last_pass = std::max(lifetime.last_pass, pass_index);
            }
        }
        if (lifetime.last_pass || lifetime.first_pass == 0) plan.resources.push_back(std::move(lifetime));
    }
    return Result<ExecutionPlan>::Success(std::move(plan));
}
} // namespace art::render_graph
