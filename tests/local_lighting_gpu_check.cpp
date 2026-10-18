#include <art/renderer/LocalLighting.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <cstdlib>
#include <string>
#include <iostream>
int main() {
    using namespace art::renderer;
    using namespace art::qhwi_adapter;
    const auto* value=std::getenv("ART_LIGHT_FIXTURE_MODE");
    const std::string mode=value?value:"point";
    if(mode!="off"&&mode!="point"&&mode!="spot"&&mode!="outside-range"&&mode!="outside-cone")return 2;
    std::vector<LocalLight> source;
    LocalLight light;light.position={0,0,1};light.range=3;light.intensity=.5f;
    light.color={1,0,0};
    if(mode=="spot"||mode=="outside-cone") {
        light.type=LocalLightType::Spot;light.color={0,0,1};
        light.direction={0,0,mode=="spot"?-1.f:1.f};
    }
    if(mode=="outside-range")light.range=.1f;
    if(mode!="off")source.push_back(light);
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
    const std::array passes{PbrFramePass::DirectionalShadow,PbrFramePass::Scene};
    std::cout<<"Local-light GPU fixture: "<<mode<<"\n";
    return RunInstancedPbrGeometry(vertices,indices,draws,instances,passes,lights)?0:1;
}
