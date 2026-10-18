#pragma once
#include <art/render-graph/GraphExecutor.hpp>
#include <array>
#include <memory>
namespace art::renderer {
struct LightingFrameBuffers {rhi::BufferHandle clusters,constants;};
// Externally synchronized session owner. The resource device must outlive this
// owner and every native reference. Cancel only before submission; otherwise
// Retire after the last submitted fence, then Collect through completion.
class LightingResources {
public:
    Result<void> Initialize(rhi::IResourceDevice& device,const render_graph::ExecutionPlan& plan,
        gpu_memory::Budget budget={128ull*1024*1024,512,0});
    LightingFrameBuffers Buffers(std::size_t slot)const noexcept;
    Result<void> Cancel();
    Result<void> Retire(rhi::FencePoint after);
    Result<void> Collect();
    gpu_memory::Statistics Statistics()const noexcept;
private:
    std::unique_ptr<gpu_memory::GpuMemory> memory_;
    std::array<render_graph::GraphResources,2> frames_;
    std::array<gpu_memory::BufferLease,2> constants_;
    rhi::FencePoint retireAfter_;
    render_graph::ResourceId cluster_=render_graph::InvalidResource;
};
}
