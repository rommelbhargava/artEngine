#include "TaskTrace.hpp"
#include <art/task-executors/ThreadPoolExecutor.hpp>
#include <algorithm>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>

namespace art::task {
namespace {
template<class F, class... Args>
Result<void> Invoke(const F& callback, Args... args) {
    if (!callback) return Result<void>::Success();
    try { return callback(args...); }
    catch (const std::exception& e) {
        return Result<void>::Failure(Error(ErrorCode::DependencyFailed,
            std::string("Task callback threw: ") + e.what()));
    } catch (...) {
        return Result<void>::Failure(Error(ErrorCode::DependencyFailed, "Task callback threw"));
    }
}
struct Cleanup {
    const CompiledTaskGraph& graph;
    const std::vector<ParallelTaskBinding>& bindings;
    std::vector<unsigned char>& initialized;
    ~Cleanup() noexcept {
        for (auto it = graph.Order().rbegin(); it != graph.Order().rend(); ++it) {
            if (!initialized[it->index]) continue;
            initialized[it->index] = 0;
            try { auto ignored = Invoke(bindings[it->index].cleanup); (void)ignored; }
            catch (...) {}
        }
    }
};
}
Result<ExecutionReport> ThreadPoolExecutor::Run(const CompiledTaskGraph& graph,
    std::span<const ParallelTaskBinding> bindings, std::stop_token stop,
    const diagnostics::Diagnostics* diagnostics) const {
    const auto nodes = graph.Nodes();
    const auto count = nodes.size();
    if (!workers_ || bindings.size() != count)
        return Result<ExecutionReport>::Failure(Error(ErrorCode::InvalidArgument,
            "Worker count must be positive and every task needs one binding"));
    std::vector<ParallelTaskBinding> callbacks(count);
    std::vector<unsigned char> bound(count, 0), initialized(count, 0), status(count, 0);
    for (const auto& binding : bindings) {
        const auto i = binding.id.index;
        if (i >= count || nodes[i].id != binding.id || bound[i] || !binding.execute)
            return Result<ExecutionReport>::Failure(Error(ErrorCode::InvalidArgument,
                "Invalid, duplicate or incomplete task binding"));
        callbacks[i] = binding;
        bound[i] = 1;
    }
    ExecutionReport report;
    report.tasks.reserve(count);
    for (const auto& node : nodes) report.tasks.push_back(TaskOutcome{node.id});
    std::vector<std::vector<std::size_t>> prerequisites(count);
    for (const auto& edge : graph.Edges())
        prerequisites[edge.dependent.index].push_back(edge.prerequisite.index);
    Cleanup cleanup{graph, callbacks, initialized};
    detail::TaskTrace trace(diagnostics);
    for (const auto& node : nodes) trace.Event(node.id, "task.transition", TaskState::Created);
    if (!count) return Result<ExecutionReport>::Success(std::move(report));
    std::mutex mutex;
    std::condition_variable changed;
    std::stop_source cancellation;
    std::stop_callback forward_stop(stop, [&] {
        cancellation.request_stop();
        { std::lock_guard lock(mutex); } // Synchronize with the wait transition.
        changed.notify_all();
    });
    auto token = cancellation.get_token();
    bool started = false, abort = false;
    std::size_t finished = 0;
    std::exception_ptr internal_error;
    // All scheduler status and report publication is protected by mutex.
    auto ready = [&]() -> std::size_t {
        for (const auto id : graph.Order()) {
            if (status[id.index]) continue;
            if (token.stop_requested()) return id.index;
            bool complete = true;
            for (auto p : prerequisites[id.index])
                if (status[p] != 2) { complete = false; break; }
            if (complete) return id.index;
        }
        return count;
    };
    auto worker = [&] {
        try {
            for (;;) {
                std::size_t index;
                bool blocked = false, cancelled = false;
                {
                    std::unique_lock lock(mutex);
                    changed.wait(lock, [&] {
                        return abort || (started && (finished == count || ready() != count));
                    });
                    if (abort || finished == count) return;
                    index = ready();
                    status[index] = 1;
                    cancelled = token.stop_requested();
                    for (auto p : prerequisites[index])
                        if (status[p] == 2 && report.tasks[p].state != TaskState::Completed)
                            blocked = true;
                }
                TaskOutcome outcome{nodes[index].id};
                if (cancelled || blocked) {
                    outcome.state = TaskState::Cancelled;
                    outcome.failure_phase = cancelled ? FailurePhase::Cancellation : FailurePhase::Dependency;
                    outcome.error.emplace(cancelled ? ErrorCode::Cancelled : ErrorCode::DependencyFailed,
                        cancelled ? "Task cancelled before initialization" : "Prerequisite did not succeed");
                } else {
                    trace.Event(outcome.id, "task.initialize.begin", TaskState::Created, "initialize");
                    auto init = Invoke(callbacks[index].initialize, token);
                    if (!init) {
                        outcome.state = init.GetError().code == ErrorCode::Cancelled ?
                            TaskState::Cancelled : TaskState::Failed;
                        outcome.failure_phase = FailurePhase::Initialize;
                        outcome.error = std::move(init).GetError();
                    } else {
                        initialized[index] = 1;
                        trace.Event(outcome.id, "task.transition", TaskState::Initialized);
                        if (token.stop_requested()) {
                            outcome.state = TaskState::Cancelled;
                            outcome.failure_phase = FailurePhase::Cancellation;
                            outcome.error.emplace(ErrorCode::Cancelled, "Task cancelled after initialization");
                        } else {
                            trace.Event(outcome.id, "task.transition", TaskState::Ready);
                            trace.Event(outcome.id, "task.transition", TaskState::Running);
                            auto result = Invoke(callbacks[index].execute, token);
                            outcome.state = result ? TaskState::Completed :
                                (result.GetError().code == ErrorCode::Cancelled ? TaskState::Cancelled : TaskState::Failed);
                            if (!result) {
                                outcome.failure_phase = FailurePhase::Execute;
                                outcome.error = std::move(result).GetError();
                            }
                        }
                    }
                }
                trace.Outcome(outcome);
                {
                    std::lock_guard lock(mutex);
                    report.tasks[index] = std::move(outcome);
                    status[index] = 2;
                    ++finished;
                }
                changed.notify_all();
            }
        } catch (...) {
            {
                std::lock_guard lock(mutex);
                if (!internal_error) internal_error = std::current_exception();
                abort = true;
            }
            cancellation.request_stop();
            changed.notify_all();
        }
    };
    std::vector<std::thread> threads;
    threads.reserve(std::min(workers_, count));
    try {
        for (std::size_t i = 0; i < std::min(workers_, count); ++i) threads.emplace_back(worker);
    } catch (...) {
        { std::lock_guard lock(mutex); abort = true; }
        changed.notify_all();
        for (auto& thread : threads) thread.join();
        throw;
    }
    { std::lock_guard lock(mutex); started = true; }
    changed.notify_all();
    for (auto& thread : threads) thread.join();
    if (internal_error) std::rethrow_exception(internal_error);
    // Reverse topological cleanup preserves dependent-before-prerequisite lifetime.
    for (auto it = graph.Order().rbegin(); it != graph.Order().rend(); ++it) {
        const auto i = it->index;
        if (!initialized[i]) continue;
        initialized[i] = 0;
        trace.Event(report.tasks[i].id, "task.cleanup.begin", report.tasks[i].state, "cleanup");
        auto result = Invoke(callbacks[i].cleanup);
        trace.Event(report.tasks[i].id, "task.cleanup.end", report.tasks[i].state, "cleanup",
            result ? nullptr : &result.GetError());
        if (!result) report.tasks[i].cleanup_error = std::move(result).GetError();
    }
    return Result<ExecutionReport>::Success(std::move(report));
}
} // namespace art::task
