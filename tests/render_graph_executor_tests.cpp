#include <art/render-graph/GraphExecutor.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <memory>
#include <vector>

namespace {
class FakeCommandList final : public art::rhi::ICommandList {
public:
    explicit FakeCommandList(art::rhi::QueueHandle queue) : queue_(queue) {}
    art::rhi::QueueHandle Queue() const noexcept override { return queue_; }
    art::rhi::CommandState State() const noexcept override { return state_; }
    art::Result<void> Begin() override { state_ = art::rhi::CommandState::Recording; return art::Result<void>::Success(); }
    art::Result<void> End() override { state_ = art::rhi::CommandState::Executable; return art::Result<void>::Success(); }
    art::Result<void> Reset() override { state_ = art::rhi::CommandState::Initial; return art::Result<void>::Success(); }
    art::Result<void> Barrier(const art::rhi::BufferBarrier& barrier) override { barriers.push_back(barrier); return art::Result<void>::Success(); }
    art::Result<void> Barrier(const art::rhi::TextureBarrier& barrier) override { texture_barriers.push_back(barrier); return art::Result<void>::Success(); }
    art::Result<void> CopyBuffer(const art::rhi::BufferCopy&) override { return art::Result<void>::Success(); }
    std::vector<art::rhi::BufferBarrier> barriers;
    std::vector<art::rhi::TextureBarrier> texture_barriers;
private:
    art::rhi::QueueHandle queue_;
    art::rhi::CommandState state_ = art::rhi::CommandState::Initial;
};

class FakeDevice final : public art::rhi::IDevice {
public:
    const art::rhi::Capabilities& GetCapabilities() const noexcept override { return capabilities; }
    art::Result<art::rhi::QueueHandle> GetQueue(art::rhi::QueueType) override { return art::Result<art::rhi::QueueHandle>::Success(queue); }
    art::Result<art::rhi::BufferHandle> CreateBuffer(const art::rhi::BufferDesc&) override { ++created_buffers; return art::Result<art::rhi::BufferHandle>::Success(buffer); }
    art::Result<art::rhi::TextureHandle> CreateTexture(const art::rhi::TextureDesc&) override { ++created_textures; return art::Result<art::rhi::TextureHandle>::Success(texture); }
    art::Result<void> DestroyBuffer(art::rhi::BufferHandle value) override { destroyed.push_back(value); return art::Result<void>::Success(); }
    art::Result<void> DestroyTexture(art::rhi::TextureHandle value) override { destroyed_textures.push_back(value); return art::Result<void>::Success(); }
    art::Result<void> WriteBuffer(art::rhi::BufferHandle, std::uint64_t, std::span<const std::byte>) override { return art::Result<void>::Success(); }
    art::Result<void> ReadBuffer(art::rhi::BufferHandle, std::uint64_t, std::span<std::byte>) override { return art::Result<void>::Success(); }
    art::Result<std::unique_ptr<art::rhi::ICommandList>> CreateCommandList(art::rhi::QueueHandle requested) override {
        auto list = std::make_unique<FakeCommandList>(requested); last_list = list.get();
        return art::Result<std::unique_ptr<art::rhi::ICommandList>>::Success(std::move(list));
    }
    art::Result<art::rhi::FencePoint> Submit(art::rhi::QueueHandle submitted, std::span<art::rhi::ICommandList* const> commands, std::span<const art::rhi::FencePoint>) override {
        ++submit_count; submitted_queue = submitted; submitted_commands = commands.size();
        if (commands.size() == 1) {
            recorded_barriers = static_cast<FakeCommandList*>(commands[0])->barriers;
            recorded_texture_barriers = static_cast<FakeCommandList*>(commands[0])->texture_barriers;
        }
        return art::Result<art::rhi::FencePoint>::Success({queue, 1});
    }
    art::Result<std::uint64_t> CompletedValue(art::rhi::QueueHandle) override { return art::Result<std::uint64_t>::Success(completed); }
    art::Result<bool> Wait(art::rhi::FencePoint, std::chrono::milliseconds) override { return art::Result<bool>::Success(true); }
    art::Result<void> WaitIdle() override { return art::Result<void>::Success(); }
    art::rhi::Capabilities capabilities{};
    art::rhi::QueueHandle queue{1, 1, 1};
    art::rhi::BufferHandle buffer{1, 1, 1};
    art::rhi::TextureHandle texture{1, 1, 1};
    FakeCommandList* last_list = nullptr;
    std::vector<art::rhi::BufferBarrier> recorded_barriers;
    std::vector<art::rhi::TextureBarrier> recorded_texture_barriers;
    std::vector<art::rhi::BufferHandle> destroyed;
    std::vector<art::rhi::TextureHandle> destroyed_textures;
    std::uint64_t completed = 0;
    std::size_t created_buffers = 0, created_textures = 0, submit_count = 0, submitted_commands = 0;
    art::rhi::QueueHandle submitted_queue{};
};
}

TEST_CASE("Render graph executor records derived transitions on one queue", "[render-graph]") {
    art::render_graph::RenderGraph graph;
    const auto resource = graph.CreateTransientBuffer("geometry", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    [[maybe_unused]] const auto upload = graph.AddPass("upload", {{resource, art::render_graph::Access::Write, art::rhi::ResourceState::CopyDestination}});
    [[maybe_unused]] const auto draw = graph.AddPass("draw", {{resource, art::render_graph::Access::Read, art::rhi::ResourceState::Vertex}});
    const auto plan = graph.Compile();
    REQUIRE(plan);
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 64});
    art::render_graph::GraphResources physical;
    REQUIRE(physical.AllocateTransientBuffers(plan.Value(), memory));
    REQUIRE(physical.Buffers().size() == 1);
    art::render_graph::GraphExecutor executor;
    const auto submitted = executor.Execute(plan.Value(), device, device.queue, physical.Buffers());
    REQUIRE(submitted);
    REQUIRE(submitted.Value().value == 1);
    REQUIRE(physical.Retire(memory, submitted.Value()));
    REQUIRE(memory.GetStatistics().pending_retirement_bytes == 32);
    REQUIRE(memory.Collect());
    REQUIRE(device.destroyed.empty());
    device.completed = 1;
    REQUIRE(memory.Collect());
    REQUIRE(device.destroyed == std::vector<art::rhi::BufferHandle>{device.buffer});
    REQUIRE(device.submit_count == 1);
    REQUIRE(device.submitted_commands == 1);
    REQUIRE(device.submitted_queue == device.queue);
    REQUIRE(device.recorded_barriers.size() == 2);
    CHECK(device.recorded_barriers[0].before == art::rhi::ResourceState::Undefined);
    CHECK(device.recorded_barriers[0].after == art::rhi::ResourceState::CopyDestination);
    CHECK(device.recorded_barriers[1].before == art::rhi::ResourceState::CopyDestination);
    CHECK(device.recorded_barriers[1].after == art::rhi::ResourceState::Vertex);
}


TEST_CASE("Graph resource allocation cancels unsubmitted buffers after a budget failure", "[render-graph]") {
    art::render_graph::RenderGraph graph;
    [[maybe_unused]] const auto first = graph.CreateTransientBuffer("first", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    [[maybe_unused]] const auto second = graph.CreateTransientBuffer("second", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    const auto plan = graph.Compile();
    REQUIRE(plan);
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 48});
    art::render_graph::GraphResources physical;
    REQUIRE_FALSE(physical.AllocateTransientBuffers(plan.Value(), memory));
    REQUIRE(physical.Buffers().empty());
    REQUIRE(memory.GetStatistics().live_allocations == 0);
    REQUIRE(device.destroyed == std::vector<art::rhi::BufferHandle>{device.buffer});
}


TEST_CASE("Graph resources reuse one buffer for disjoint lifetimes", "[render-graph]") {
    art::render_graph::RenderGraph graph;
    const auto first = graph.CreateTransientBuffer("first", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    const auto second = graph.CreateTransientBuffer("second", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    [[maybe_unused]] const auto first_pass = graph.AddPass("first", {{first, art::render_graph::Access::Write, art::rhi::ResourceState::CopyDestination}});
    [[maybe_unused]] const auto second_pass = graph.AddPass("second", {{second, art::render_graph::Access::Write, art::rhi::ResourceState::CopyDestination}});
    const auto plan = graph.Compile();
    REQUIRE(plan);
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 32});
    art::render_graph::GraphResources physical;
    REQUIRE(physical.AllocateTransientBuffers(plan.Value(), memory));
    REQUIRE(device.created_buffers == 1);
    REQUIRE(physical.Buffers().size() == 2);
    REQUIRE(physical.Buffers()[0].buffer == physical.Buffers()[1].buffer);
    REQUIRE(memory.GetStatistics().live_bytes == 32);
    const auto dump = art::render_graph::Describe(plan.Value());
    REQUIRE(dump.find("resource " + std::to_string(first) + " first transient lifetime=0-0 buffer=32") != std::string::npos);
    REQUIRE(dump.find("pass " + std::to_string(second_pass) + " second") != std::string::npos);
}


TEST_CASE("Graph resources do not reuse buffers with incompatible usage", "[render-graph]") {
    art::render_graph::RenderGraph graph;
    const auto source = graph.CreateTransientBuffer("source", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Vertex, .memory = art::rhi::MemoryType::DeviceLocal});
    const auto target = graph.CreateTransientBuffer("target", {.size_bytes = 32, .usage = art::rhi::BufferUsage::Index, .memory = art::rhi::MemoryType::DeviceLocal});
    [[maybe_unused]] const auto source_pass = graph.AddPass("source", {{source, art::render_graph::Access::Write, art::rhi::ResourceState::CopyDestination}});
    [[maybe_unused]] const auto target_pass = graph.AddPass("target", {{target, art::render_graph::Access::Write, art::rhi::ResourceState::CopyDestination}});
    const auto plan = graph.Compile();
    REQUIRE(plan);
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 64});
    art::render_graph::GraphResources physical;
    REQUIRE(physical.AllocateTransientBuffers(plan.Value(), memory));
    REQUIRE(device.created_buffers == 2);
    REQUIRE(memory.GetStatistics().live_bytes == 64);
}

TEST_CASE("Graph resources reuse disjoint transient textures and retire them", "[render-graph]") {
    art::render_graph::RenderGraph graph;
    const auto first = graph.CreateTransientTexture("first", {.width = 4, .height = 4, .mip_levels = 1, .format = art::rhi::Format::RGBA8Unorm, .usage = art::rhi::TextureUsage::Storage});
    const auto second = graph.CreateTransientTexture("second", {.width = 4, .height = 4, .mip_levels = 1, .format = art::rhi::Format::RGBA8Unorm, .usage = art::rhi::TextureUsage::Storage});
    [[maybe_unused]] const auto first_pass = graph.AddPass("first", {{first, art::render_graph::Access::Write, art::rhi::ResourceState::ShaderWrite}});
    [[maybe_unused]] const auto second_pass = graph.AddPass("second", {{second, art::render_graph::Access::Write, art::rhi::ResourceState::ShaderWrite}});
    const auto plan = graph.Compile();
    REQUIRE(plan);
    FakeDevice device;
    art::gpu_memory::GpuMemory memory(device, {.device_local_bytes = 64});
    art::render_graph::GraphResources physical;
    REQUIRE(physical.AllocateTransientTextures(plan.Value(), memory));
    REQUIRE(device.created_textures == 1);
    REQUIRE(physical.Textures().size() == 2);
    REQUIRE(physical.Textures()[0].texture == physical.Textures()[1].texture);
    REQUIRE(art::render_graph::Describe(plan.Value()).find("texture=4x4 mips=1") != std::string::npos);
    art::render_graph::GraphExecutor executor;
    const auto submitted = executor.Execute(plan.Value(), device, device.queue, {}, physical.Textures());
    REQUIRE(submitted);
    REQUIRE(device.recorded_texture_barriers.size() == 2);
    REQUIRE(physical.Retire(memory, {device.queue, 2}));
    device.completed = 2;
    REQUIRE(memory.Collect());
    REQUIRE(device.destroyed_textures == std::vector<art::rhi::TextureHandle>{device.texture});
}
