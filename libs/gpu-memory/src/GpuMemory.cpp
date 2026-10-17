#include <art/gpu-memory/GpuMemory.hpp>
#include <algorithm>
namespace art::gpu_memory {
namespace { Error Failure(ErrorCode code, const char* message) { return Error(code, message); } }
GpuMemory::GpuMemory(rhi::IDevice& device, Budget budget) : device_(device), budget_(budget) {}
std::uint64_t& GpuMemory::Used(rhi::MemoryType memory) noexcept { if (memory == rhi::MemoryType::Upload) return upload_used_; if (memory == rhi::MemoryType::Readback) return readback_used_; return device_local_used_; }
std::uint64_t GpuMemory::BudgetFor(rhi::MemoryType memory) const noexcept { if (memory == rhi::MemoryType::Upload) return budget_.upload_bytes; if (memory == rhi::MemoryType::Readback) return budget_.readback_bytes; return budget_.device_local_bytes; }
Result<BufferLease> GpuMemory::AllocateBuffer(rhi::BufferDesc description) {
    if (description.size_bytes == 0) return Result<BufferLease>::Failure(Failure(ErrorCode::InvalidArgument, "GPU allocation size must be positive"));
    auto& used = Used(description.memory); const auto budget = BudgetFor(description.memory);
    if (budget == 0 || used > budget || description.size_bytes > budget - used) return Result<BufferLease>::Failure(Failure(ErrorCode::OutOfMemory, "GPU memory budget exceeded"));
    auto buffer = device_.CreateBuffer(description); if (!buffer) return Result<BufferLease>::Failure(std::move(buffer).GetError());
    BufferLease lease{buffer.Value(), description.memory, description.size_bytes}; used += description.size_bytes; records_.push_back({lease, {}, false}); return Result<BufferLease>::Success(lease);
}
Result<void> GpuMemory::Retire(BufferLease lease, rhi::FencePoint after) {
    if (!lease || !after) return Result<void>::Failure(Failure(ErrorCode::InvalidArgument, "Retirement requires a live lease and fence"));
    const auto found = std::find_if(records_.begin(), records_.end(), [&](const Record& record) { return record.lease.buffer == lease.buffer; });
    if (found == records_.end() || found->retiring) return Result<void>::Failure(Failure(ErrorCode::NotFound, "GPU lease is not live"));
    found->retiring = true; found->retire_after = after; return Result<void>::Success();
}
Result<void> GpuMemory::Cancel(BufferLease lease) {
    if (!lease) return Result<void>::Failure(Failure(ErrorCode::InvalidArgument, "Cancellation requires a live lease"));
    const auto found = std::find_if(records_.begin(), records_.end(), [&](const Record& record) { return record.lease.buffer == lease.buffer; });
    if (found == records_.end() || found->retiring) return Result<void>::Failure(Failure(ErrorCode::NotFound, "GPU lease cannot be cancelled after submission"));
    auto destroyed = device_.DestroyBuffer(found->lease.buffer);
    if (!destroyed) return destroyed;
    Used(found->lease.memory) -= found->lease.size_bytes;
    records_.erase(found);
    return Result<void>::Success();
}
Result<void> GpuMemory::Collect() {
    for (auto it = records_.begin(); it != records_.end();) {
        if (!it->retiring) { ++it; continue; }
        auto completed = device_.CompletedValue(it->retire_after.queue); if (!completed) return Result<void>::Failure(std::move(completed).GetError());
        if (completed.Value() < it->retire_after.value) { ++it; continue; }
        auto destroyed = device_.DestroyBuffer(it->lease.buffer); if (!destroyed) return destroyed;
        Used(it->lease.memory) -= it->lease.size_bytes; it = records_.erase(it);
    } return Result<void>::Success();
}
Statistics GpuMemory::GetStatistics() const noexcept { Statistics result; for (const auto& record : records_) { if (record.retiring) { result.pending_retirement_bytes += record.lease.size_bytes; ++result.pending_retirements; } else { result.live_bytes += record.lease.size_bytes; ++result.live_allocations; } } return result; }
} // namespace art::gpu_memory
