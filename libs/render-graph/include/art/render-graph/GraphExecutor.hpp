#pragma once

#include <art/core/Result.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <art/rhi/Device.hpp>
#include <art/gpu-memory/GpuMemory.hpp>

#include <functional>
#include <span>
#include <vector>

namespace art::render_graph {
// Physical resources are supplied by their owner. Allocation and retirement
// remain separate from recording into a caller-owned command list.
struct BufferBinding {
    ResourceId resource = InvalidResource; rhi::BufferHandle buffer;
    rhi::ResourceState initial_state=rhi::ResourceState::Undefined;
};
struct TextureBinding {
    ResourceId resource = InvalidResource; rhi::TextureHandle texture;
    rhi::ResourceState initial_state=rhi::ResourceState::Undefined;
};
using PassRecorder=std::function<Result<void>(const CompiledPass&,rhi::ICommandList&)>;

class GraphResources {
public:
    [[nodiscard]] Result<void> AllocateTransientBuffers(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory);
    [[nodiscard]] Result<void> AllocateTransientTextures(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory);
    [[nodiscard]] std::span<const BufferBinding> Buffers() const noexcept { return buffers_; }
    [[nodiscard]] std::span<const TextureBinding> Textures() const noexcept { return textures_; }
    [[nodiscard]] Result<void> Retire(gpu_memory::GpuMemory& memory, rhi::FencePoint after);
    // Only for allocations that have never been submitted.
    [[nodiscard]] Result<void> Cancel(gpu_memory::GpuMemory& memory);
private:
    struct Allocation { gpu_memory::BufferLease lease; rhi::BufferDesc description; std::size_t last_pass = 0; };
    struct TextureAllocation { gpu_memory::TextureLease lease; rhi::TextureDesc description; std::size_t last_pass = 0; };
    std::vector<Allocation> allocations_;
    std::vector<TextureAllocation> texture_allocations_;
    std::vector<BufferBinding> buffers_;
    std::vector<TextureBinding> textures_;
};

class GraphExecutor {
public:
    // Borrows an already-recording list. Preflight rejects incomplete/invalid
    // bindings before emitting commands. On backend/pass failure the caller must
    // abandon the list; Record never ends/submits it or assumes GPU ownership.
    [[nodiscard]] Result<void> Record(const ExecutionPlan& plan,rhi::ICommandList& commands,
        std::span<const BufferBinding> buffers,std::span<const TextureBinding> textures={},
        const PassRecorder& recordPass={}) const;
    [[nodiscard]] Result<rhi::FencePoint> Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                   rhi::QueueHandle queue,
                                                   std::span<const BufferBinding> buffers) const;
    [[nodiscard]] Result<rhi::FencePoint> Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                   rhi::QueueHandle queue,
                                                   std::span<const BufferBinding> buffers,
                                                   std::span<const TextureBinding> textures) const;
};
} // namespace art::render_graph
