#pragma once
#include <art/rhi/Types.hpp>
#include <art/core/Result.hpp>
#include <chrono>
#include <cstddef>
#include <memory>
#include <span>

namespace art::rhi {
// Implemented by adapters. Device outlives every command-list object.
class ICommandList {
public:
    virtual ~ICommandList()=default;
    [[nodiscard]] virtual QueueHandle Queue() const noexcept=0;
    [[nodiscard]] virtual CommandState State() const noexcept=0;
    [[nodiscard]] virtual Result<void> Begin()=0;
    [[nodiscard]] virtual Result<void> End()=0;
    [[nodiscard]] virtual Result<void> Reset()=0;
    [[nodiscard]] virtual Result<void> Barrier(const BufferBarrier& barrier)=0;
    [[nodiscard]] virtual Result<void> Barrier(const TextureBarrier& barrier)=0;
    [[nodiscard]] virtual Result<void> CopyBuffer(const BufferCopy& copy)=0;
};
// Resource-only adapters can serve shared allocation/retirement without claiming
// command submission or presentation support. Externally synchronized; the owner
// supplies a real completion timeline through CompletedValue.
class IResourceDevice {
public:
    virtual ~IResourceDevice()=default;
    [[nodiscard]] virtual const Capabilities& GetCapabilities() const noexcept=0;
    [[nodiscard]] virtual Result<BufferHandle> CreateBuffer(const BufferDesc& desc)=0;
    [[nodiscard]] virtual Result<TextureHandle> CreateTexture(const TextureDesc& desc)=0;
    // Invalidates identity immediately; native storage survives submitted uses.
    [[nodiscard]] virtual Result<void> DestroyBuffer(BufferHandle buffer)=0;
    [[nodiscard]] virtual Result<void> DestroyTexture(TextureHandle texture)=0;
    [[nodiscard]] virtual Result<std::uint64_t> CompletedValue(QueueHandle queue)=0;
};
class IDevice:public IResourceDevice {
public:
    virtual ~IDevice()=default;
    [[nodiscard]] virtual Result<QueueHandle> GetQueue(QueueType type)=0;
    [[nodiscard]] virtual Result<void> WriteBuffer(BufferHandle buffer,
        std::uint64_t offset, std::span<const std::byte> bytes)=0;
    [[nodiscard]] virtual Result<void> ReadBuffer(BufferHandle buffer,
        std::uint64_t offset, std::span<std::byte> bytes)=0;
    [[nodiscard]] virtual Result<std::unique_ptr<ICommandList>> CreateCommandList(QueueHandle queue)=0;
    // Arrays are borrowed only during Submit; adapters retain all submitted storage.
    [[nodiscard]] virtual Result<FencePoint> Submit(QueueHandle queue,
        std::span<ICommandList* const> commands, std::span<const FencePoint> waits={})=0;
    // false = timed out, true = complete; errors are separate.
    [[nodiscard]] virtual Result<bool> Wait(FencePoint point, std::chrono::milliseconds timeout)=0;
    [[nodiscard]] virtual Result<void> WaitIdle()=0;
};
} // namespace art::rhi
