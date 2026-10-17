#include <art/gpu-memory/GpuMemory.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

namespace {
class FakeDevice final : public art::rhi::IDevice {
public:
    const art::rhi::Capabilities& GetCapabilities() const noexcept override { return capabilities; }
    art::Result<art::rhi::QueueHandle> GetQueue(art::rhi::QueueType) override { return art::Result<art::rhi::QueueHandle>::Success(queue); }
    art::Result<art::rhi::BufferHandle> CreateBuffer(const art::rhi::BufferDesc&) override {
        return art::Result<art::rhi::BufferHandle>::Success({1, ++next_buffer, 1});
    }
    art::Result<art::rhi::TextureHandle> CreateTexture(const art::rhi::TextureDesc&) override { return art::Result<art::rhi::TextureHandle>::Failure(art::Error{art::ErrorCode::Unsupported}); }
    art::Result<void> DestroyBuffer(art::rhi::BufferHandle buffer) override { destroyed.push_back(buffer); return art::Result<void>::Success(); }
    art::Result<void> DestroyTexture(art::rhi::TextureHandle) override { return art::Result<void>::Success(); }
    art::Result<void> WriteBuffer(art::rhi::BufferHandle, std::uint64_t, std::span<const std::byte>) override { return art::Result<void>::Success(); }
    art::Result<void> ReadBuffer(art::rhi::BufferHandle, std::uint64_t, std::span<std::byte>) override { return art::Result<void>::Success(); }
    art::Result<std::unique_ptr<art::rhi::ICommandList>> CreateCommandList(art::rhi::QueueHandle) override { return art::Result<std::unique_ptr<art::rhi::ICommandList>>::Failure(art::Error{art::ErrorCode::Unsupported}); }
    art::Result<art::rhi::FencePoint> Submit(art::rhi::QueueHandle, std::span<art::rhi::ICommandList* const>, std::span<const art::rhi::FencePoint>) override { return art::Result<art::rhi::FencePoint>::Failure(art::Error{art::ErrorCode::Unsupported}); }
    art::Result<std::uint64_t> CompletedValue(art::rhi::QueueHandle) override { return art::Result<std::uint64_t>::Success(completed); }
    art::Result<bool> Wait(art::rhi::FencePoint, std::chrono::milliseconds) override { return art::Result<bool>::Success(true); }
    art::Result<void> WaitIdle() override { return art::Result<void>::Success(); }
    art::rhi::Capabilities capabilities{};
    art::rhi::QueueHandle queue{1, 1, 1};
    std::uint32_t next_buffer = 0;
    std::uint64_t completed = 0;
    std::vector<art::rhi::BufferHandle> destroyed;
};
}

TEST_CASE("GPU memory defers retirement until its fence completes", "[gpu-memory]") {
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 64, .upload_bytes = 16, .readback_bytes = 16});
    auto lease = memory.AllocateBuffer({.size_bytes = 32, .memory = art::rhi::MemoryType::DeviceLocal});
    REQUIRE(lease);
    REQUIRE(memory.Retire(lease.Value(), {device.queue, 4}));
    REQUIRE(memory.Collect());
    REQUIRE(device.destroyed.empty());
    REQUIRE(memory.GetStatistics().pending_retirement_bytes == 32);
    device.completed = 4;
    REQUIRE(memory.Collect());
    REQUIRE(device.destroyed == std::vector<art::rhi::BufferHandle>{lease.Value().buffer});
    REQUIRE(memory.GetStatistics().live_bytes == 0);
}

TEST_CASE("GPU memory rejects allocations beyond their memory-class budget", "[gpu-memory]") {
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 16, .upload_bytes = 8, .readback_bytes = 8});
    REQUIRE(memory.AllocateBuffer({.size_bytes = 16, .memory = art::rhi::MemoryType::DeviceLocal}));
    auto overflow = memory.AllocateBuffer({.size_bytes = 1, .memory = art::rhi::MemoryType::DeviceLocal});
    REQUIRE_FALSE(overflow);
    REQUIRE(overflow.GetError().code == art::ErrorCode::OutOfMemory);
}
