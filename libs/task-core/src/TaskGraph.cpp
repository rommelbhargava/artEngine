#include <art/task-core/TaskGraph.hpp>
#include <algorithm>
#include <functional>
#include <queue>
#include <utility>

namespace art::task {
namespace {
std::string Describe(TaskId id) {
    return std::to_string(id.domain) + ":" + std::to_string(id.index) + ":" +
        std::to_string(id.generation);
}
}
TaskGraph::TaskGraph() noexcept : domain_(detail::AllocateHandleDomain()) {}

bool TaskGraph::Contains(TaskId id) const noexcept {
    return domain_ != 0 && id.domain == domain_ && id.generation == 1 &&
        id.index < nodes_.size();
}

Result<TaskId> TaskGraph::AddTask(std::string name) {
    if (domain_ == 0 || nodes_.size() >= TaskId::invalid_index)
        return Result<TaskId>::Failure(Error(ErrorCode::OutOfMemory, "Task identity space exhausted"));
    TaskId id{domain_, static_cast<std::uint32_t>(nodes_.size()), 1};
    nodes_.push_back(TaskNode{id, std::move(name), TaskState::Created});
    return Result<TaskId>::Success(id);
}

Result<void> TaskGraph::AddDependency(TaskId prerequisite, TaskId dependent) {
    if (!Contains(prerequisite) || !Contains(dependent))
        return Result<void>::Failure(Error(ErrorCode::NotFound,
            "Dependency references a missing task or a different graph",
            {{"prerequisite", Describe(prerequisite)}, {"dependent", Describe(dependent)},
             {"graph_domain", std::to_string(domain_)}}));
    DependencyEdge edge{prerequisite, dependent};
    if (std::find(edges_.begin(), edges_.end(), edge) == edges_.end())
        edges_.push_back(edge);
    return Result<void>::Success();
}

Result<CompiledTaskGraph> TaskGraph::Compile() const {
    CompiledTaskGraph compiled;
    compiled.nodes_ = nodes_;
    compiled.edges_ = edges_;
    std::vector<std::size_t> incoming(nodes_.size(), 0);
    std::vector<std::vector<std::uint32_t>> successors(nodes_.size());
    for (const auto& edge : edges_) {
        ++incoming[edge.dependent.index];
        successors[edge.prerequisite.index].push_back(edge.dependent.index);
    }
    std::priority_queue<std::uint32_t, std::vector<std::uint32_t>, std::greater<>> ready;
    for (std::size_t i = 0; i < nodes_.size(); ++i)
        if (incoming[i] == 0) ready.push(static_cast<std::uint32_t>(i));
    compiled.order_.reserve(nodes_.size());
    while (!ready.empty()) {
        const auto index = ready.top();
        ready.pop();
        compiled.order_.push_back(nodes_[index].id);
        for (const auto dependent : successors[index])
            if (--incoming[dependent] == 0) ready.push(dependent);
    }
    if (compiled.order_.size() != nodes_.size()) {
        Error error(ErrorCode::DependencyFailed, "Task graph contains a dependency cycle");
        // The residual includes cycle members and tasks blocked downstream.
        for (std::size_t i = 0; i < nodes_.size(); ++i)
            if (incoming[i] != 0)
                error.context.push_back({"blocked_task", Describe(nodes_[i].id)});
        return Result<CompiledTaskGraph>::Failure(std::move(error));
    }
    return Result<CompiledTaskGraph>::Success(std::move(compiled));
}
} // namespace art::task
