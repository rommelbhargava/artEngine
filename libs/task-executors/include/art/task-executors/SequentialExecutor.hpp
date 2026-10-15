#pragma once
#include <art/task-core/TaskGraph.hpp>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace art::diagnostics { class Diagnostics; }
namespace art::task {
using TaskCallback = std::function<Result<void>()>;
struct TaskBinding {
    TaskId id;
    TaskCallback initialize; // Optional: absent means successful initialization.
    TaskCallback execute;    // Required.
    TaskCallback cleanup;    // Optional: absent means successful cleanup.
};
enum class FailurePhase { None, Dependency, Initialize, Execute, Cancellation };
struct TaskOutcome {
    TaskId id;
    TaskState state = TaskState::Created;
    FailurePhase failure_phase = FailurePhase::None;
    std::optional<Error> error;
    std::optional<Error> cleanup_error;
};
struct ExecutionReport {
    // In node insertion order. Owns all outcomes and errors.
    std::vector<TaskOutcome> tasks;
    [[nodiscard]] bool Succeeded() const noexcept;
};
class SequentialExecutor {
public:
    // Synchronous caller-thread execution. Bindings are copied before callbacks.
    // Invalid bindings fail before any callback; task failures return a report.
    [[nodiscard]] Result<ExecutionReport> Run(
        const CompiledTaskGraph& graph, std::span<const TaskBinding> bindings,
        const diagnostics::Diagnostics* diagnostics = nullptr) const;
};
} // namespace art::task
