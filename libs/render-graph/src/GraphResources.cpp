#include <art/render-graph/GraphExecutor.hpp>

#include <algorithm>

namespace art::render_graph {
namespace {
Error Failure(const char* message) { return Error(ErrorCode::InvalidArgument, message); }
bool SameDescription(const rhi::BufferDesc& left, const rhi::BufferDesc& right) {
    return left.size_bytes == right.size_bytes && left.usage == right.usage && left.memory == right.memory;
}
bool SameDescription(const rhi::TextureDesc& left, const rhi::TextureDesc& right) {
    return left.width == right.width && left.height == right.height && left.mip_levels == right.mip_levels && left.format == right.format && left.usage == right.usage;
}
}

Result<void> GraphResources::AllocateTransientTextures(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory) {
    if (!texture_allocations_.empty()) return Result<void>::Failure(Failure("Graph textures are already allocated"));
    std::vector<const ResourceLifetime*> resources;
    for (const auto& resource : plan.resources) if (!resource.imported && resource.texture) resources.push_back(&resource);
    std::sort(resources.begin(), resources.end(), [](const auto* left, const auto* right) {
        return left->first_pass == right->first_pass ? left->id < right->id : left->first_pass < right->first_pass;
    });
    for (const auto* resource : resources) {
        auto reusable = std::find_if(texture_allocations_.begin(), texture_allocations_.end(), [&](const auto& allocation) {
            return allocation.last_pass < resource->first_pass && SameDescription(*resource->texture, allocation.description);
        });
        if (reusable != texture_allocations_.end()) {
            reusable->last_pass = resource->last_pass;
            textures_.push_back({resource->id, reusable->lease.texture});
            continue;
        }
        auto lease = memory.AllocateTexture(*resource->texture);
        if (!lease) {
            auto error = lease.GetError();
            auto cancelled = Cancel(memory);
            if (!cancelled) error.context.push_back({"cleanup", cancelled.GetError().message});
            return Result<void>::Failure(std::move(error));
        }
        texture_allocations_.push_back({lease.Value(), *resource->texture, resource->last_pass});
        textures_.push_back({resource->id, lease.Value().texture});
    }
    return Result<void>::Success();
}

Result<void> GraphResources::AllocateTransientBuffers(const ExecutionPlan& plan, gpu_memory::GpuMemory& memory) {
    if (!allocations_.empty()) return Result<void>::Failure(Failure("Graph resources are already allocated"));
    std::vector<const ResourceLifetime*> resources;
    for (const auto& resource : plan.resources) if (!resource.imported && resource.buffer) resources.push_back(&resource);
    std::sort(resources.begin(), resources.end(), [](const auto* left, const auto* right) {
        return left->first_pass == right->first_pass ? left->id < right->id : left->first_pass < right->first_pass;
    });
    for (const auto* resource : resources) {
        auto reusable = std::find_if(allocations_.begin(), allocations_.end(), [&](const Allocation& allocation) {
            return allocation.last_pass < resource->first_pass && SameDescription(*resource->buffer, allocation.description);
        });
        if (reusable != allocations_.end()) {
            reusable->last_pass = resource->last_pass;
            buffers_.push_back({resource->id, reusable->lease.buffer});
            continue;
        }
        auto lease = memory.AllocateBuffer(*resource->buffer);
        if (!lease) {
            auto error=lease.GetError();
            auto cancelled=Cancel(memory);
            if(!cancelled)error.context.push_back({"cleanup",cancelled.GetError().message});
            return Result<void>::Failure(std::move(error));
        }
        allocations_.push_back({lease.Value(), *resource->buffer, resource->last_pass});
        buffers_.push_back({resource->id, lease.Value().buffer});
    }
    return Result<void>::Success();
}

Result<void> GraphResources::Cancel(gpu_memory::GpuMemory& memory) {
    while(!allocations_.empty()) {
        auto cancelled=memory.Cancel(allocations_.back().lease);
        if(!cancelled)return cancelled;
        allocations_.pop_back();
    }
    buffers_.clear();
    while (!texture_allocations_.empty()) {
        auto cancelled = memory.Cancel(texture_allocations_.back().lease);
        if (!cancelled) return cancelled;
        texture_allocations_.pop_back();
    }
    textures_.clear();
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
    for (const auto& allocation : texture_allocations_) {
        auto retired = memory.Retire(allocation.lease, after);
        if (!retired) return retired;
    }
    texture_allocations_.clear();
    textures_.clear();
    return Result<void>::Success();
}
} // namespace art::render_graph
