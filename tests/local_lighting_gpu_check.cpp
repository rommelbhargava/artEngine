#include <art/renderer/LocalLighting.hpp>
#include <art/renderer/ClusteredLighting.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/renderer/LightingExecution.hpp>
#include <cstdlib>
#include <string>
#include <iostream>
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
    const auto* graphSetting=std::getenv("ART_GRAPH_EXECUTOR");
    if(!graphSetting||std::string(graphSetting)!="0")graphRecorder=[plan=plan.Value()](art::rhi::ICommandList& commands,
        const PbrFrameResources& resources,const PbrPassRecorder& record)->art::Result<void> {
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
    std::cout<<"Local-light GPU fixture: "<<mode<<"\n";
    return RunInstancedPbrGeometry(vertices,indices,draws,instances,passes,lights,{},graphRecorder)?0:1;
}
