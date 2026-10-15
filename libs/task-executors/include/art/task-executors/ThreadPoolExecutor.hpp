#pragma once
#include <art/task-executors/SequentialExecutor.hpp>
#include <cstddef>
#include <stop_token>

namespace art::task {
using CancellableTaskCallback = std::function<Result<void>(std::stop_token)>;
struct ParallelTaskBinding {
    TaskId id;
    CancellableTaskCallback initialize;
    CancellableTaskCallback execute;
    TaskCallback cleanup;
};
class ThreadPoolExecutor {
public:
    // A bounded pool is created per synchronous Run; every worker joins before return.
    explicit ThreadPoolExecutor(std::size_t workers) noexcept : workers_(workers) {}
    [[nodiscard]] Result<ExecutionReport> Run(const CompiledTaskGraph& graph,
        std::span<const ParallelTaskBinding> bindings, std::stop_token stop = {},
        const diagnostics::Diagnostics* diagnostics = nullptr) const;
private:
    std::size_t workers_;
};
} // namespace art::task
