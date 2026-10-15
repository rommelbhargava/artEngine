#pragma once

#include <art/core/Handle.hpp>
#include <art/core/Result.hpp>
#include <span>
#include <string>
#include <vector>

namespace art::task {
struct TaskTag;
using TaskId = Handle<TaskTag>;

enum class TaskState { Created, Initialized, Ready, Running, Completed, Failed, Cancelled };
struct TaskNode {
    TaskId id;
    std::string name;
    TaskState initial_state = TaskState::Created;
};
struct DependencyEdge {
    TaskId prerequisite;
    TaskId dependent;
    friend bool operator==(const DependencyEdge&, const DependencyEdge&) = default;
};

// An owning, read-only snapshot. Views borrow its lifetime; execution state is separate.
class CompiledTaskGraph {
public:
    [[nodiscard]] std::span<const TaskNode> Nodes() const noexcept { return nodes_; }
    [[nodiscard]] std::span<const DependencyEdge> Edges() const noexcept { return edges_; }
    [[nodiscard]] std::span<const TaskId> Order() const noexcept { return order_; }
private:
    friend class TaskGraph;
    std::vector<TaskNode> nodes_;
    std::vector<DependencyEdge> edges_;
    std::vector<TaskId> order_;
};

// Append-only builder. Externally synchronize mutation and compilation.
// IDs remain valid for this builder and its snapshots. No removal/reuse in this API.
class TaskGraph {
public:
    TaskGraph() noexcept;
    TaskGraph(const TaskGraph&) = delete;
    TaskGraph& operator=(const TaskGraph&) = delete;
    TaskGraph(TaskGraph&&) = delete;
    TaskGraph& operator=(TaskGraph&&) = delete;

    [[nodiscard]] Result<TaskId> AddTask(std::string name);
    // Duplicate edges are a successful no-op. Cycles are diagnosed by Compile().
    [[nodiscard]] Result<void> AddDependency(TaskId prerequisite, TaskId dependent);
    [[nodiscard]] bool Contains(TaskId id) const noexcept;
    // Lowest insertion index wins among ready nodes. Does not execute callbacks.
    [[nodiscard]] Result<CompiledTaskGraph> Compile() const;
private:
    std::uint64_t domain_;
    std::vector<TaskNode> nodes_;
    std::vector<DependencyEdge> edges_;
};
} // namespace art::task
