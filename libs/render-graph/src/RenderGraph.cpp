#include <art/render-graph/RenderGraph.hpp>
#include <algorithm>
#include <deque>

namespace art::render_graph {
namespace { Error Failure(const char* message) { return Error(ErrorCode::DependencyFailed, message); } }
ResourceId RenderGraph::CreateTransient(std::string name) { resources_.push_back({std::move(name), false}); return static_cast<ResourceId>(resources_.size() - 1); }
ResourceId RenderGraph::Import(std::string name) { resources_.push_back({std::move(name), true}); return static_cast<ResourceId>(resources_.size() - 1); }
PassId RenderGraph::AddPass(std::string name, std::vector<ResourceUse> uses, std::vector<PassId> after) { passes_.push_back({std::move(name), std::move(uses), std::move(after)}); return static_cast<PassId>(passes_.size() - 1); }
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
    return Result<ExecutionPlan>::Success(std::move(plan));
}
} // namespace art::render_graph
