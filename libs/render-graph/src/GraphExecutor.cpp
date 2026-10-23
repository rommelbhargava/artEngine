#include <art/render-graph/GraphExecutor.hpp>

#include <algorithm>
#include <unordered_map>

namespace art::render_graph {
namespace {
Error Failure(const char* message) { return Error(ErrorCode::InvalidArgument, message); }
}

Result<void> GraphExecutor::Record(const ExecutionPlan& plan,rhi::ICommandList& commands,
    std::span<const BufferBinding> buffers,std::span<const TextureBinding> textures,
    const PassRecorder& recordPass) const {
    if(commands.State()!=rhi::CommandState::Recording)
        return Result<void>::Failure(Failure("Graph recording requires an already-recording command list"));
    struct Bound {
        ResourceId id; rhi::BufferHandle buffer; rhi::TextureHandle texture;
        rhi::ResourceState state; std::size_t canonical; bool written=false;
    };
    auto compatible=[](bool buffer,rhi::ResourceState state) {
        if(static_cast<unsigned>(state)>static_cast<unsigned>(rhi::ResourceState::Present))return false;
        if(buffer)return state!=rhi::ResourceState::ColorAttachment&&state!=rhi::ResourceState::DepthAttachment&&state!=rhi::ResourceState::Present;
        return state!=rhi::ResourceState::Vertex&&state!=rhi::ResourceState::Index&&state!=rhi::ResourceState::Uniform;
    };
    std::vector<ResourceId> resourceIds;
    for(const auto& resource:plan.resources) {
        if(resource.id==InvalidResource||std::find(resourceIds.begin(),resourceIds.end(),resource.id)!=resourceIds.end())
            return Result<void>::Failure(Failure("Invalid or duplicate compiled resource ID"));
        resourceIds.push_back(resource.id);
    }
    std::vector<Bound> bound;
    std::unordered_map<ResourceId,std::size_t> lookup;
    auto add=[&](ResourceId id,rhi::BufferHandle buffer,rhi::TextureHandle texture,rhi::ResourceState state)->bool {
        auto resource=std::find_if(plan.resources.begin(),plan.resources.end(),[&](const auto& r){return r.id==id;});
        if(id==InvalidResource||resource==plan.resources.end()||lookup.contains(id)||
           (resource->buffer&&texture)||(!buffer&&!texture)||!compatible(bool(buffer),state))return false;
        auto canonical=bound.size();
        for(std::size_t i=0;i<bound.size();++i)if((buffer&&buffer==bound[i].buffer)||(texture&&texture==bound[i].texture)) {
            const auto other=std::find_if(plan.resources.begin(),plan.resources.end(),[&](const auto& r){return r.id==bound[i].id;});
            if(resource->first_pass<=other->last_pass&&other->first_pass<=resource->last_pass)return false;
            if(state!=bound[i].state)return false;
            if(resource->buffer&&other->buffer) {
                const auto& a=*resource->buffer;const auto& b=*other->buffer;
                if(a.size_bytes!=b.size_bytes||a.usage!=b.usage||a.memory!=b.memory)return false;
            }
            canonical=bound[i].canonical;
        }
        lookup.emplace(id,bound.size());bound.push_back({id,buffer,texture,state,canonical});return true;
    };
    for(const auto& b:buffers)if(!add(b.resource,b.buffer,{},b.initial_state))
        return Result<void>::Failure(Failure("Invalid, duplicate, unknown or overlapping graph buffer binding"));
    for(const auto& t:textures)if(!add(t.resource,{},t.texture,t.initial_state))
        return Result<void>::Failure(Failure("Invalid, duplicate, unknown or overlapping graph texture binding"));
    // Entire plan is checked before the first barrier or user callback.
    std::vector<PassId> seen;
    for(const auto& pass:plan.passes) {
        if(pass.id==InvalidPass||std::find(seen.begin(),seen.end(),pass.id)!=seen.end())
            return Result<void>::Failure(Failure("Invalid or duplicate compiled pass ID"));
        for(auto dependency:pass.dependencies)if(std::find(seen.begin(),seen.end(),dependency)==seen.end())
            return Result<void>::Failure(Failure("Compiled pass dependency is not ordered before its consumer"));
        seen.push_back(pass.id);
        std::vector<ResourceId> used;
        for(const auto& use:pass.uses) {
            if(std::find(used.begin(),used.end(),use.resource)!=used.end())
                return Result<void>::Failure(Failure("A pass declares the same resource more than once"));
            used.push_back(use.resource);
            auto found=lookup.find(use.resource);
            if(found==lookup.end())return Result<void>::Failure(Failure("Graph resource has no physical binding"));
            const auto& b=bound[found->second];
            if((use.access!=Access::Read&&use.access!=Access::Write)||use.state==rhi::ResourceState::Undefined||!compatible(bool(b.buffer),use.state))
                return Result<void>::Failure(Failure("Graph access has an incompatible physical resource type/state"));
        }
    }
    for(const auto& pass:plan.passes) {
        for(const auto& use:pass.uses) {
            auto& b=bound[bound[lookup.at(use.resource)].canonical];
            // Same-state write hazards still require ordering (e.g. consecutive UAV dispatches).
            if(b.state!=use.state||b.written||use.access==Access::Write) {
                auto result=b.buffer?commands.Barrier(rhi::BufferBarrier{b.buffer,b.state,use.state}):
                    commands.Barrier(rhi::TextureBarrier{b.texture,b.state,use.state});
                if(!result) {auto error=result.GetError();error.context.push_back({"pass",pass.name});return Result<void>::Failure(std::move(error));}
                b.state=use.state;
            }
            b.written=use.access==Access::Write;
        }
        if(recordPass) {
            auto result=recordPass(pass,commands);
            if(!result) {auto error=result.GetError();error.context.push_back({"pass",pass.name});return Result<void>::Failure(std::move(error));}
        }
    }
    return Result<void>::Success();
}

Result<rhi::FencePoint> GraphExecutor::Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                rhi::QueueHandle queue,
                                                std::span<const BufferBinding> buffers) const {
    return Execute(plan, device, queue, buffers, {});
}

Result<rhi::FencePoint> GraphExecutor::Execute(const ExecutionPlan& plan, rhi::IDevice& device,
                                                rhi::QueueHandle queue,
                                                std::span<const BufferBinding> buffers,
                                                std::span<const TextureBinding> textures) const {
    if (!queue) return Result<rhi::FencePoint>::Failure(Failure("Render graph requires a graphics queue"));
    auto list = device.CreateCommandList(queue);
    if (!list) return Result<rhi::FencePoint>::Failure(std::move(list).GetError());
    auto begun = list.Value()->Begin();
    if (!begun) return Result<rhi::FencePoint>::Failure(std::move(begun).GetError());
    auto recorded=Record(plan,*list.Value(),buffers,textures);
    if(!recorded)return Result<rhi::FencePoint>::Failure(std::move(recorded).GetError());
    auto ended = list.Value()->End();
    if (!ended) return Result<rhi::FencePoint>::Failure(std::move(ended).GetError());
    rhi::ICommandList* raw[] = {list.Value().get()};
    return device.Submit(queue, raw);
}
} // namespace art::render_graph
