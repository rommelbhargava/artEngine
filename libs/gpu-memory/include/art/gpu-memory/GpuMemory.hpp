#pragma once

#include <art/core/Result.hpp>
#include <art/rhi/Device.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace art::gpu_memory {
struct Budget { std::uint64_t device_local_bytes = 0, upload_bytes = 0, readback_bytes = 0; };
struct Statistics { std::uint64_t live_bytes = 0, pending_retirement_bytes = 0; std::size_t live_allocations = 0, pending_retirements = 0; };
struct BufferLease {
    rhi::BufferHandle buffer;
    rhi::MemoryType memory = rhi::MemoryType::DeviceLocal;
    std::uint64_t size_bytes = 0;
    explicit operator bool() const noexcept { return static_cast<bool>(buffer); }
};
class GpuMemory {
public:
    explicit GpuMemory(rhi::IDevice& device, Budget budget);
    [[nodiscard]] Result<BufferLease> AllocateBuffer(rhi::BufferDesc description);
    [[nodiscard]] Result<void> Retire(BufferLease lease, rhi::FencePoint after);
    // Releases an allocation that was never submitted to a device queue.
    [[nodiscard]] Result<void> Cancel(BufferLease lease);
    [[nodiscard]] Result<void> Collect();
    [[nodiscard]] Statistics GetStatistics() const noexcept;
private:
    struct Record { BufferLease lease; rhi::FencePoint retire_after; bool retiring = false; };
    [[nodiscard]] std::uint64_t& Used(rhi::MemoryType memory) noexcept;
    [[nodiscard]] std::uint64_t BudgetFor(rhi::MemoryType memory) const noexcept;
    rhi::IDevice& device_; Budget budget_;
    std::uint64_t device_local_used_ = 0, upload_used_ = 0, readback_used_ = 0;
    std::vector<Record> records_;
};
} // namespace art::gpu_memory
