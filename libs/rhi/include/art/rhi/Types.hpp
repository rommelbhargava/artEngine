#pragma once
#include <art/core/Handle.hpp>
#include <cstdint>
#include <vector>

namespace art::rhi {
struct BufferTag;
struct TextureTag;
struct QueueTag;
using BufferHandle = Handle<BufferTag>;
using TextureHandle = Handle<TextureTag>;
using QueueHandle = Handle<QueueTag>;

enum class QueueType { Graphics, Compute, Transfer };
enum class MemoryType { DeviceLocal, Upload, Readback };
enum class Format { RGBA8Unorm, RGBA8Srgb, BGRA8Unorm, R32Float, Depth32Float };
enum class BufferUsage : std::uint32_t {
    None=0, CopySource=1, CopyDestination=2, Vertex=4, Index=8, Uniform=16, Storage=32
};
enum class TextureUsage : std::uint32_t {
    None=0, CopySource=1, CopyDestination=2, Sampled=4, Storage=8, ColorAttachment=16, DepthAttachment=32
};
constexpr BufferUsage operator|(BufferUsage a, BufferUsage b) noexcept {
    return static_cast<BufferUsage>(static_cast<std::uint32_t>(a)|static_cast<std::uint32_t>(b));
}
constexpr TextureUsage operator|(TextureUsage a, TextureUsage b) noexcept {
    return static_cast<TextureUsage>(static_cast<std::uint32_t>(a)|static_cast<std::uint32_t>(b));
}
enum class ResourceState { Undefined, CopySource, CopyDestination, ShaderRead, ShaderWrite, Vertex, Index, Uniform, ColorAttachment, DepthAttachment, Present };
enum class CommandState { Initial, Recording, Executable, Pending, Invalid };

struct BufferDesc {
    std::uint64_t size_bytes=0;
    BufferUsage usage=BufferUsage::None;
    MemoryType memory=MemoryType::DeviceLocal;
};
struct TextureDesc {
    std::uint32_t width=0, height=0, mip_levels=1;
    Format format=Format::RGBA8Unorm;
    TextureUsage usage=TextureUsage::None;
};
struct FormatSupport {
    Format format=Format::RGBA8Unorm;
    TextureUsage usages=TextureUsage::None;
};
struct Capabilities {
    // Zero/false/empty never implies support. Adapters fill actual limits.
    std::uint64_t max_buffer_bytes=0;
    std::uint32_t max_texture_dimension_2d=0, max_texture_mip_levels=0;
    BufferUsage buffer_usages=BufferUsage::None;
    bool upload_memory=false, readback_memory=false;
    bool graphics_queue=false, compute_queue=false, transfer_queue=false;
    std::vector<FormatSupport> formats;
};
struct BufferCopy {
    BufferHandle source, destination;
    std::uint64_t source_offset=0, destination_offset=0, size_bytes=0;
};
struct BufferBarrier {
    BufferHandle buffer;
    ResourceState before=ResourceState::Undefined, after=ResourceState::CopyDestination;
};
struct TextureBarrier {
    TextureHandle texture;
    ResourceState before=ResourceState::Undefined, after=ResourceState::CopyDestination;
};
// Device-owned queue timeline: values are positive and never reused.
struct FencePoint {
    QueueHandle queue;
    std::uint64_t value=0;
    explicit operator bool() const noexcept { return static_cast<bool>(queue) && value!=0; }
    friend bool operator==(const FencePoint&,const FencePoint&)=default;
};
} // namespace art::rhi
