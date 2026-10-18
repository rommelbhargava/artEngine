#include <art/renderer/LightingResources.hpp>
#include <art/renderer/ClusteredLighting.hpp>
#include <art/core/HandlePool.hpp>
#include <cstdlib>
#include <iostream>
using namespace art;
class Device final:public rhi::IResourceDevice {
    struct Allocation{};
    HandlePool<Allocation> buffers;
public:
    unsigned created=0,destroyed=0,failAt=0;
    bool failCompleted=false,failDestroy=false;
    std::uint64_t completed=0;
    rhi::Capabilities caps;
    rhi::QueueHandle queue{9,0,1};
    const rhi::Capabilities& GetCapabilities()const noexcept override{return caps;}
    Result<rhi::BufferHandle> CreateBuffer(const rhi::BufferDesc&)override {
        if(++created==failAt)return Result<rhi::BufferHandle>::Failure(Error{ErrorCode::OutOfMemory,"injected allocation failure"});
        auto value=buffers.Emplace();if(!value)return Result<rhi::BufferHandle>::Failure(value.GetError());
        const auto h=value.Value();return Result<rhi::BufferHandle>::Success({h.domain,h.index,h.generation});
    }
    Result<rhi::TextureHandle> CreateTexture(const rhi::TextureDesc&)override{return Result<rhi::TextureHandle>::Failure(Error{ErrorCode::Unsupported});}
    Result<void> DestroyBuffer(rhi::BufferHandle h)override {
        if(failDestroy)return Result<void>::Failure(Error{ErrorCode::DeviceLost,"injected destroy failure"});
        auto result=buffers.Erase({h.domain,h.index,h.generation});if(result)++destroyed;return result;
    }
    Result<void> DestroyTexture(rhi::TextureHandle)override{return Result<void>::Failure(Error{ErrorCode::Unsupported});}
    Result<std::uint64_t> CompletedValue(rhi::QueueHandle q)override {
        if(failCompleted)return Result<std::uint64_t>::Failure(Error{ErrorCode::DeviceLost,"injected completion failure"});
        if(q!=queue)return Result<std::uint64_t>::Failure(Error{ErrorCode::NotFound});
        return Result<std::uint64_t>::Success(completed);
    }
    bool Live(rhi::BufferHandle h){return buffers.Contains({h.domain,h.index,h.generation});}
    std::size_t Size(){return buffers.Size();}
};
int main(){
    using namespace renderer;
    unsigned count=0;auto check=[&](bool value){++count;if(!value){std::cerr<<"Lighting resource check failed: "<<count<<"\n";std::exit(1);}};
    auto plan=BuildClusteredLightingPlan(true);check(bool(plan));
    const auto clusterBytes=ClusterListBytes({}).Value(),allBytes=clusterBytes*2+512;
    Device device;LightingResources resources;
    check(bool(resources.Initialize(device,plan.Value())));
    check(device.Size()==4&&resources.Statistics().live_bytes==allBytes);
    const auto first=resources.Buffers(0),second=resources.Buffers(1);
    check(first.clusters&&first.constants&&second.clusters&&second.constants);
    check(first.clusters!=second.clusters&&first.constants!=second.constants);
    check(!resources.Buffers(2).clusters);
    check(!resources.Initialize(device,plan.Value()));
    check(!resources.Retire({}));check(device.Size()==4);
    const rhi::FencePoint after{device.queue,3};
    check(bool(resources.Retire(after)));
    check(!resources.Cancel());
    check(!resources.Retire({device.queue,4}));
    check(resources.Statistics().live_bytes==0&&resources.Statistics().pending_retirement_bytes==allBytes);
    check(!resources.Buffers(0).clusters&&!resources.Buffers(1).constants);
    check(bool(resources.Collect()));check(device.destroyed==0&&device.Live(first.clusters));
    device.completed=2;check(bool(resources.Collect()));check(device.Size()==4);
    device.failCompleted=true;check(!resources.Collect());check(device.Size()==4);
    device.failCompleted=false;device.completed=3;
    check(bool(resources.Collect()));check(device.Size()==0&&device.destroyed==4);
    check(resources.Statistics().pending_retirement_bytes==0);
    check(!device.Live(first.clusters)&&!device.Live(first.constants));
    LightingResources reuse;check(bool(reuse.Initialize(device,plan.Value())));
    check(reuse.Buffers(0).clusters!=first.clusters);check(!device.Live(first.clusters));
    check(bool(reuse.Cancel()));check(device.Size()==0&&reuse.Statistics().live_bytes==0);
    for(unsigned fail=1;fail<=4;++fail){
        Device failing;failing.failAt=fail;LightingResources partial;
        auto result=partial.Initialize(failing,plan.Value());
        check(!result&&result.GetError().code==ErrorCode::OutOfMemory);
        check(failing.created==fail&&failing.destroyed==fail-1);
        check(failing.Size()==0&&partial.Statistics().live_bytes==0);
        check(bool(partial.Cancel()));
    }
    for(const gpu_memory::Budget budget:{gpu_memory::Budget{clusterBytes*2-1,512,0},gpu_memory::Budget{clusterBytes*2,256,0},gpu_memory::Budget{0,512,0}}){
        Device limited;LightingResources bounded;auto result=bounded.Initialize(limited,plan.Value(),budget);
        check(!result&&result.GetError().code==ErrorCode::OutOfMemory);
        check(limited.Size()==0&&bounded.Statistics().live_bytes==0);
    }
    Device cancelling;LightingResources retry;
    check(bool(retry.Initialize(cancelling,plan.Value())));
    cancelling.failDestroy=true;check(!retry.Cancel());check(cancelling.Size()==4);
    cancelling.failDestroy=false;check(bool(retry.Cancel()));check(cancelling.Size()==0);
    // Even if rollback itself fails, keep ownership so cancellation can retry.
    auto extended=plan.Value();extended.resources.push_back({99,"extra",false,rhi::BufferDesc{32,rhi::BufferUsage::Storage},0,0});
    Device rollback;rollback.failAt=2;rollback.failDestroy=true;LightingResources retryPartial;
    auto failed=retryPartial.Initialize(rollback,extended);
    check(!failed&&failed.GetError().code==ErrorCode::OutOfMemory);check(rollback.Size()==1);
    rollback.failDestroy=false;check(bool(retryPartial.Cancel()));check(rollback.Size()==0&&retryPartial.Statistics().live_bytes==0);
    Device absent;LightingResources invalid;
    check(!invalid.Initialize(absent,render_graph::ExecutionPlan{}));check(absent.created==0);
    check(!invalid.Retire({absent.queue,1}));check(bool(invalid.Cancel()));
    std::cout<<count<<" lighting allocation, budget, partial cleanup and retirement checks passed\n";
}
