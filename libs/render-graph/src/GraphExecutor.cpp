#include <art/render-graph/GraphExecutor.hpp>

#include <unordered_map>

namespace art::render_graph {
namespace {
Error Failure(const char* message) { return Error(ErrorCode::InvalidArgument, message); }
}

Result<rhi::FencePoint> GraphExecutor::Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                rhi::QueueHandle queue,
                                                std::span<const BufferBinding> buffers) const {
    if (!queue) return Result<rhi::FencePoint>::Failure(Failure("Render graph requires a graphics queue"));
    std::unordered_map<ResourceId, rhi::BufferHandle> lookup;
    for (const auto& binding : buffers) {
        if (binding.resource == InvalidResource || !binding.buffer || !lookup.emplace(binding.resource, binding.buffer).second)
            return Result<rhi::FencePoint>::Failure(Failure("Render graph has an invalid or duplicate buffer binding"));
    }
    std::unordered_map<ResourceId, rhi::ResourceState> states;
    auto list = device.CreateCommandList(queue);
    if (!list) return Result<rhi::FencePoint>::Failure(std::move(list).GetError());
    auto begun = list.Value()->Begin();
    if (!begun) return Result<rhi::FencePoint>::Failure(std::move(begun).GetError());
    for (const auto& pass : plan.passes) {
        for (const auto& use : pass.uses) {
            const auto found = lookup.find(use.resource);
            // Texture realization will be added with a texture binding contract.
            if (found == lookup.end()) return Result<rhi::FencePoint>::Failure(Failure("Render graph resource has no physical buffer binding"));
            const auto before = states.contains(use.resource) ? states[use.resource] : rhi::ResourceState::Undefined;
            if (before != use.state) {
                auto barrier = list.Value()->Barrier({found->second, before, use.state});
                if (!barrier) return Result<rhi::FencePoint>::Failure(std::move(barrier).GetError());
                states[use.resource] = use.state;
            }
        }
    }
    auto ended = list.Value()->End();
    if (!ended) return Result<rhi::FencePoint>::Failure(std::move(ended).GetError());
    rhi::ICommandList* raw[] = {list.Value().get()};
    return device.Submit(queue, raw);
}
} // namespace art::render_graph
