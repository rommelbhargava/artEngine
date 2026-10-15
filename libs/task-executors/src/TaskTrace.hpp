#pragma once
#include <art/task-executors/SequentialExecutor.hpp>
#include <art/diagnostics/Diagnostics.hpp>

namespace art::task::detail {
inline const char* StateName(TaskState state) noexcept {
    switch (state) {
    case TaskState::Created: return "Created";
    case TaskState::Initialized: return "Initialized";
    case TaskState::Ready: return "Ready";
    case TaskState::Running: return "Running";
    case TaskState::Completed: return "Completed";
    case TaskState::Failed: return "Failed";
    case TaskState::Cancelled: return "Cancelled";
    }
    return "Unknown";
}
inline const char* PhaseName(FailurePhase phase) noexcept {
    switch (phase) {
    case FailurePhase::None: return "none";
    case FailurePhase::Dependency: return "dependency";
    case FailurePhase::Initialize: return "initialize";
    case FailurePhase::Execute: return "execute";
    case FailurePhase::Cancellation: return "cancellation";
    }
    return "unknown";
}
// Best-effort observation: never allows a sink/allocation failure into execution.
// The caller retains the diagnostic context until synchronous Run returns.
class TaskTrace {
public:
    explicit TaskTrace(const diagnostics::Diagnostics* diagnostics) noexcept
        : diagnostics_(diagnostics), run_(diagnostics ? art::detail::AllocateHandleDomain() : 0) {}
    void Event(TaskId id, const char* event, TaskState state,
               const char* phase = "none", const Error* error = nullptr) const noexcept {
        if (!diagnostics_) return;
        try {
            auto ignored = diagnostics_->EmitLazy(error ? diagnostics::Level::Error : diagnostics::Level::Debug, [&] {
                diagnostics::DiagnosticEvent result;
                result.category = "task.execution";
                result.message = event;
                result.correlation_id = run_;
                result.context = {{"task_domain", std::to_string(id.domain)},
                    {"task_index", std::to_string(id.index)}, {"task_generation", std::to_string(id.generation)},
                    {"state", StateName(state)}, {"phase", phase}};
                if (error) {
                    result.context.push_back({"error_code", std::to_string(static_cast<unsigned>(error->code))});
                    result.context.push_back({"error_message", error->message});
                    for (const auto& item : error->context)
                        result.context.push_back({"error." + item.key, item.value});
                }
                return result;
            });
            (void)ignored;
        } catch (...) {}
    }
    void Outcome(const TaskOutcome& outcome) const noexcept {
        Event(outcome.id, "task.transition", outcome.state, PhaseName(outcome.failure_phase),
            outcome.error ? &*outcome.error : nullptr);
    }
private:
    const diagnostics::Diagnostics* diagnostics_;
    std::uint64_t run_;
};
}
