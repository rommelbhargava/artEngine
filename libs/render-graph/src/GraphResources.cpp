#include <art/render-graph/GraphExecutor.hpp>

namespace art::render_graph {
namespace { Error Failure(const char* message) { return Error(ErrorCode::InvalidArgument, message); } }

Result<void> GraphResources::AllocateTransientBuffers(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory) {
    if (!allocations_.empty()) return Result<void>::Failure(Failure("Graph resources are already allocated"));
    for (const auto& resource : plan.resources) {
        if (resource.imported || !resource.buffer) continue;
        auto lease = memory.AllocateBuffer(*resource.buffer);
        if (!lease) {
            for (const auto& allocated : allocations_) [[maybe_unused]] const auto cancelled = memory.Cancel(allocated.lease);
            allocations_.clear();
            buffers_.clear();
            return Result<void>::Failure(std::move(lease).GetError());
        }
        allocations_.push_back({resource.id, lease.Value()});
        buffers_.push_back({resource.id, lease.Value().buffer});
    }
    return Result<void>::Success();
}

Result<void> GraphResources::Retire(gpu_memory::GpuMemory& memory, rhi::FencePoint after) {
    if (!after) return Result<void>::Failure(Failure("Graph resources require a submission fence for retirement"));
    for (const auto& allocation : allocations_) {
        auto retired = memory.Retire(allocation.lease, after);
        if (!retired) return retired;
    }
    allocations_.clear();
    buffers_.clear();
    return Result<void>::Success();
}
} // namespace art::render_graph
