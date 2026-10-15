#include "TaskTrace.hpp"
#include <art/task-executors/SequentialExecutor.hpp>
#include <exception>
#include <string>
#include <utility>

namespace art::task {
namespace {
Result<void> Invoke(const TaskCallback& callback) {
    if (!callback) return Result<void>::Success();
    try {
        return callback();
    } catch (const std::exception& exception) {
        return Result<void>::Failure(Error(ErrorCode::DependencyFailed,
            std::string("Task callback threw: ") + exception.what()));
    } catch (...) {
        return Result<void>::Failure(Error(ErrorCode::DependencyFailed,
            "Task callback threw an unknown exception"));
    }
}
// Covers allocation/other executor exceptions after successful initialization.
// Mark consumed before calling user code so even a throwing cleanup runs once.
struct CleanupGuard {
    const std::vector<TaskBinding>& callbacks;
    std::vector<std::size_t>& initialized;
    ~CleanupGuard() noexcept {
        while (!initialized.empty()) {
            const auto index = initialized.back();
            initialized.pop_back();
            try {
                if (callbacks[index].cleanup) {
                    auto ignored = callbacks[index].cleanup();
                    (void)ignored;
                }
            } catch (...) {}
        }
    }
};
}
bool ExecutionReport::Succeeded() const noexcept {
    for (const auto& task : tasks)
        if (task.state != TaskState::Completed || task.cleanup_error) return false;
    return true;
}

Result<ExecutionReport> SequentialExecutor::Run(
    const CompiledTaskGraph& graph, std::span<const TaskBinding> bindings,
    const diagnostics::Diagnostics* diagnostics) const {
    const auto nodes = graph.Nodes();
    if (bindings.size() != nodes.size())
        return Result<ExecutionReport>::Failure(Error(ErrorCode::InvalidArgument,
            "Exactly one binding is required per task"));
    std::vector<TaskBinding> callbacks(nodes.size());
    std::vector<bool> bound(nodes.size(), false);
    for (const auto& binding : bindings) {
        const auto index = binding.id.index;
        if (index >= nodes.size() || nodes[index].id != binding.id ||
            bound[index] || !binding.execute)
            return Result<ExecutionReport>::Failure(Error(ErrorCode::InvalidArgument,
                "Invalid, duplicate or incomplete task binding",
                {{"task_index", std::to_string(index)}}));
        callbacks[index] = binding;
        bound[index] = true;
    }
    // All bookkeeping capacity is acquired before running user callbacks.
    ExecutionReport report;
    report.tasks.reserve(nodes.size());
    for (const auto& node : nodes) report.tasks.push_back(TaskOutcome{node.id});
    std::vector<std::vector<std::size_t>> prerequisites(nodes.size());
    for (const auto& edge : graph.Edges())
        prerequisites[edge.dependent.index].push_back(edge.prerequisite.index);
    std::vector<std::size_t> initialized;
    initialized.reserve(nodes.size());
    CleanupGuard cleanup_guard{callbacks, initialized};
    detail::TaskTrace trace(diagnostics);
    for (const auto& node : nodes) trace.Event(node.id, "task.transition", TaskState::Created);
    for (const auto id : graph.Order()) {
        auto& outcome = report.tasks[id.index];
        bool blocked = false;
        for (const auto prerequisite : prerequisites[id.index]) {
            if (report.tasks[prerequisite].state != TaskState::Completed) {
                outcome.state = TaskState::Cancelled;
                outcome.failure_phase = FailurePhase::Dependency;
                outcome.error.emplace(ErrorCode::DependencyFailed,
                    "Task blocked by an unsuccessful prerequisite",
                    std::vector<ErrorContext>{{"prerequisite_index", std::to_string(prerequisite)}});
                blocked = true;
                break;
            }
        }
        if (blocked) { trace.Outcome(outcome); continue; }
        trace.Event(id, "task.initialize.begin", TaskState::Created, "initialize");
        auto init = Invoke(callbacks[id.index].initialize);
        if (!init) {
            outcome.state = TaskState::Failed;
            outcome.failure_phase = FailurePhase::Initialize;
            outcome.error = std::move(init).GetError();
            trace.Outcome(outcome);
            continue;
        }
        initialized.push_back(id.index);
        outcome.state = TaskState::Initialized;
        trace.Event(id, "task.transition", outcome.state);
        outcome.state = TaskState::Ready;
        trace.Event(id, "task.transition", outcome.state);
        outcome.state = TaskState::Running;
        trace.Event(id, "task.transition", outcome.state);
        auto executed = Invoke(callbacks[id.index].execute);
        if (!executed) {
            outcome.state = TaskState::Failed;
            outcome.failure_phase = FailurePhase::Execute;
            outcome.error = std::move(executed).GetError();
        } else {
            outcome.state = TaskState::Completed;
        }
        trace.Outcome(outcome);
    }
    // Retain prerequisite resources until all execution finishes.
    while (!initialized.empty()) {
        const auto index = initialized.back();
        initialized.pop_back();
        trace.Event(report.tasks[index].id, "task.cleanup.begin", report.tasks[index].state, "cleanup");
        auto cleaned = Invoke(callbacks[index].cleanup);
        trace.Event(report.tasks[index].id, "task.cleanup.end", report.tasks[index].state, "cleanup",
            cleaned ? nullptr : &cleaned.GetError());
        if (!cleaned) report.tasks[index].cleanup_error = std::move(cleaned).GetError();
    }
    return Result<ExecutionReport>::Success(std::move(report));
}
} // namespace art::task
