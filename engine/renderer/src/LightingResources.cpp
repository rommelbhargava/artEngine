#include <art/renderer/LightingResources.hpp>
#include <algorithm>
namespace art::renderer {
Result<void> LightingResources::Initialize(rhi::IResourceDevice& device,const render_graph::ExecutionPlan& plan,gpu_memory::Budget budget) {
    if(memory_)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Lighting resources already initialized"});
    const auto cluster=std::find_if(plan.resources.begin(),plan.resources.end(),[](const auto& r){return r.name=="cluster-light-lists";});
    if(cluster==plan.resources.end()||cluster->imported||!cluster->buffer)
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Lighting plan requires a transient cluster buffer"});
    cluster_=cluster->id;
    memory_=std::make_unique<gpu_memory::GpuMemory>(device,budget);
    for(std::size_t slot=0;slot<frames_.size();++slot) {
        auto graph=frames_[slot].AllocateTransientBuffers(plan,*memory_);
        if(!graph) {auto error=graph.GetError();auto cleanup=Cancel();if(!cleanup)error.context.push_back({"cleanup",cleanup.GetError().message});return Result<void>::Failure(std::move(error));}
        auto constant=memory_->AllocateBuffer({256,rhi::BufferUsage::Uniform,rhi::MemoryType::Upload});
        if(!constant) {auto error=constant.GetError();auto cleanup=Cancel();if(!cleanup)error.context.push_back({"cleanup",cleanup.GetError().message});return Result<void>::Failure(std::move(error));}
        constants_[slot]=constant.Value();
    }
    return Result<void>::Success();
}
LightingFrameBuffers LightingResources::Buffers(std::size_t slot)const noexcept {
    if(slot>=frames_.size())return {};
    for(const auto& b:frames_[slot].Buffers())if(b.resource==cluster_)return {b.buffer,constants_[slot].buffer};
    return {};
}
Result<void> LightingResources::Cancel() {
    if(!memory_)return Result<void>::Success();
    if(retireAfter_)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Submitted lighting resources cannot be cancelled"});
    for(std::size_t slot=0;slot<frames_.size();++slot) {
        auto graph=frames_[slot].Cancel(*memory_);if(!graph)return graph;
        if(constants_[slot]) {auto c=memory_->Cancel(constants_[slot]);if(!c)return c;constants_[slot]={};}
    }
    return Result<void>::Success();
}
Result<void> LightingResources::Retire(rhi::FencePoint after) {
    if(!memory_||!after)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Lighting retirement requires initialization and a submission fence"});
    if(retireAfter_&&(retireAfter_.queue!=after.queue||retireAfter_.value!=after.value))return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Lighting resources already retiring after another fence"});
    retireAfter_=after;
    for(std::size_t slot=0;slot<frames_.size();++slot) {
        auto graph=frames_[slot].Retire(*memory_,after);if(!graph)return graph;
        if(constants_[slot]) {auto c=memory_->Retire(constants_[slot],after);if(!c)return c;constants_[slot]={};}
    }
    return Result<void>::Success();
}
Result<void> LightingResources::Collect(){return memory_?memory_->Collect():Result<void>::Success();}
gpu_memory::Statistics LightingResources::Statistics()const noexcept{return memory_?memory_->GetStatistics():gpu_memory::Statistics{};}
}
