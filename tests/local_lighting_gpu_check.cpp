#include <art/renderer/LocalLighting.hpp>
#include <art/renderer/ClusteredLighting.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/renderer/LightingExecution.hpp>
#include <art/renderer/LightingResources.hpp>
#include <cstdlib>
#include <string>
#include <iostream>
class FixtureResourceOwner final:public art::qhwi_adapter::IPbrResourceOwner {
public:
    art::renderer::LightingResources owned;
    art::qhwi_adapter::PbrOwnedBuffers Buffers(std::size_t slot)const noexcept override {const auto b=owned.Buffers(slot);return {b.clusters,b.constants};}
    art::Result<void> Cancel()override{return owned.Cancel();}
    art::Result<void> Retire(art::rhi::FencePoint after)override{return owned.Retire(after);}
    art::Result<void> Collect()override{return owned.Collect();}
    art::qhwi_adapter::PbrMemoryStatistics Statistics()const noexcept override {const auto s=owned.Statistics();return {s.live_bytes,s.pending_retirement_bytes,s.live_allocations,s.pending_retirements};}
};
int main() {
    std::cout<<std::unitbuf;std::cerr<<std::unitbuf;
    using namespace art::renderer;
    using namespace art::qhwi_adapter;
    const auto* value=std::getenv("ART_LIGHT_FIXTURE_MODE");
    const std::string mode=value?value:"point";
    if(mode!="off"&&mode!="point"&&mode!="spot"&&mode!="outside-range"&&mode!="outside-cone"&&mode!="near-plane"&&mode!="boundary"&&mode!="overflow"&&mode!="sparse-16"&&mode!="sparse-64")return 2;
    std::vector<LocalLight> source;
    LocalLight light;light.position={0,0,1};light.range=3;light.intensity=.5f;
    light.color={1,0,0};
    if(mode=="spot"||mode=="outside-cone") {
        light.type=LocalLightType::Spot;light.color={0,0,1};
        light.direction={0,0,mode=="spot"?-1.f:1.f};
    }
    if(mode=="outside-range")light.range=.1f;
    if(mode=="near-plane")light.position={0,0,1.99995f};
    if(mode=="boundary") {light.position={.8f,.3f,1.5f};light.range=.8f;}
    if(mode!="off")source.push_back(light);
    if(mode=="overflow") {
        source.assign(64,light);
        for(unsigned i=0;i<source.size();++i) {source[i].color={float(i%3==0),float(i%3==1),float(i%3==2)};source[i].intensity=.03f;}
    }
    if(mode=="sparse-16"||mode=="sparse-64") {
        source.clear();const unsigned count=mode=="sparse-16"?16:64;
        for(unsigned i=0;i<count;++i) {
            auto sample=light;sample.position={float(i%8)*.5f-1.75f,float(i/8)*.5f-1.75f,1};
            sample.range=1.1f;sample.intensity=.03f;sample.color={.4f,.7f,1};source.push_back(sample);
        }
    }
    auto packed=PackLocalLights(source);if(!packed)return 1;
    std::vector<PbrLocalLight> lights;
    for(const auto& p:packed.Value())lights.push_back({p.values});
    const std::array<float,48> vertices{
        -1,-1,0, 0,0,1, 1,1,1,1, 0,1,
         1,-1,0, 0,0,1, 1,1,1,1, 1,1,
         1, 1,0, 0,0,1, 1,1,1,1, 1,0,
        -1, 1,0, 0,0,1, 1,1,1,1, 0,0};
    const std::array<std::uint32_t,6> indices{0,2,1,0,3,2};
    PbrDraw draw;draw.index_count=6;draw.double_sided=true;
    draw.material={0,.8f,1,1,0,0,0,0,.5f,0,0,0};
    const std::array draws{draw};const std::array instances{PbrInstance{}};
    auto plan=BuildClusteredLightingPlan(true);if(!plan)return 1;
    std::vector<PbrFramePass> passes;
    for(const auto& pass:plan.Value().passes)passes.push_back(pass.name=="Cluster assignment"?PbrFramePass::ClusterAssignment:
        pass.name=="Directional shadow"?PbrFramePass::DirectionalShadow:PbrFramePass::Scene);
    PbrGraphRecorder graphRecorder;
    const auto* abortValue=std::getenv("ART_MEMORY_FIXTURE_ABORT");
    const bool abortRecording=abortValue&&std::string(abortValue)=="1";
    const auto* graphSetting=std::getenv("ART_GRAPH_EXECUTOR");
    if(!graphSetting||std::string(graphSetting)!="0")graphRecorder=[plan=plan.Value(),abortRecording,recorded=0u](art::rhi::ICommandList& commands,
        const PbrFrameResources& resources,const PbrPassRecorder& record)mutable->art::Result<void> {
        if(abortRecording&&recorded++==1)return art::Result<void>::Failure(art::Error{art::ErrorCode::Cancelled,"Injected recording failure after a submitted frame"});
        const LightingFrameResources bindings{resources.local_lights,resources.lighting_constants,resources.cluster_lists,
            resources.color,resources.depth,resources.shadow};
        return RecordLightingPlan(plan,commands,bindings,[&](LightingPass pass)->art::Result<void> {
            switch(pass) {
            case LightingPass::ClusterAssignment:return record(PbrFramePass::ClusterAssignment);
            case LightingPass::DirectionalShadow:return record(PbrFramePass::DirectionalShadow);
            case LightingPass::Scene:return record(PbrFramePass::Scene);
            }
            return art::Result<void>::Failure(art::Error{art::ErrorCode::InvalidArgument,"Unknown fixture pass"});
        });
    };
    PbrResourceFactory factory=[plan=plan.Value()](art::rhi::IResourceDevice& device)->art::Result<std::unique_ptr<IPbrResourceOwner>> {
        auto owner=std::make_unique<FixtureResourceOwner>();
        art::gpu_memory::Budget budget{128ull*1024*1024,512,0};
        if(const char* fault=std::getenv("ART_MEMORY_FIXTURE_FAIL");fault&&std::string(fault)=="1")budget.upload_bytes=256;
        auto allocationPlan=plan;
        if(const char* mismatch=std::getenv("ART_MEMORY_FIXTURE_MISMATCH");mismatch&&std::string(mismatch)=="1")
            allocationPlan=BuildClusteredLightingPlan(true,{8,8,8,16}).Value();
        auto initialized=owner->owned.Initialize(device,allocationPlan,budget);
        if(!initialized)return art::Result<std::unique_ptr<IPbrResourceOwner>>::Failure(initialized.GetError());
        return art::Result<std::unique_ptr<IPbrResourceOwner>>::Success(std::move(owner));
    };
    std::cout<<"Local-light GPU fixture: "<<mode<<"\n";
    return RunInstancedPbrGeometry(vertices,indices,draws,instances,passes,lights,{},graphRecorder,factory)?0:1;
}
