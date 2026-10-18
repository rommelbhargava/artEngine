#include <art/renderer/LightingPlan.hpp>
#include <iostream>
int main() {
    auto plan=art::renderer::BuildDirectionalLightingPlan(true);
    if(!plan||plan.Value().passes.size()!=2)return 1;
    const auto& p=plan.Value().passes;
    if(p[0].name!="Directional shadow"||p[1].name!="PBR scene"||
        p[1].dependencies.size()!=1||p[1].dependencies[0]!=p[0].id||
        p[0].uses[0].state!=art::rhi::ResourceState::DepthAttachment||
        p[1].uses[0].state!=art::rhi::ResourceState::ShaderRead)return 1;
    auto disabled=art::renderer::BuildDirectionalLightingPlan(false);
    if(!disabled||disabled.Value().passes.size()!=1||disabled.Value().resources.size()!=2)return 1;
    std::cout<<"Lighting graph ordering, depth access and disabled feature passed\n";
}
