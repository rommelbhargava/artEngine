#pragma once

#include <art/core/Result.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <art/rhi/Device.hpp>
#include <art/gpu-memory/GpuMemory.hpp>

#include <span>
#include <vector>

namespace art::render_graph {
// Physical resources are supplied by their owner. This first executor deliberately
// handles buffers only; texture realization stays at the RHI/backend boundary.
struct BufferBinding { ResourceId resource = InvalidResource; rhi::BufferHandle buffer; };

class GraphResources {
public:
    [[nodiscard]] Result<void> AllocateTransientBuffers(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory);
    [[nodiscard]] std::span<const BufferBinding> Buffers() const noexcept { return buffers_; }
    [[nodiscard]] Result<void> Retire(gpu_memory::GpuMemory& memory, rhi::FencePoint after);
private:
    struct Allocation { gpu_memory::BufferLease lease; rhi::BufferDesc description; std::size_t last_pass = 0; };
    std::vector<Allocation> allocations_;
    std::vector<BufferBinding> buffers_;
};

class GraphExecutor {
public:
    [[nodiscard]] Result<rhi::FencePoint> Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                   rhi::QueueHandle queue,
                                                   std::span<const BufferBinding> buffers) const;
};
} // namespace art::render_graph
