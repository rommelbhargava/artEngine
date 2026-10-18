#include <art/renderer/AmbientOcclusion.hpp>
#include <cstdlib>
#include <iostream>
using namespace art::renderer;
int main() {int checks=0;auto check=[&](bool ok,const char* name){++checks;if(!ok){std::cerr<<name<<" failed\n";std::exit(1);}};
    check(ResolveAmbientOcclusion(AmbientOcclusionMode::Off).Value()==AmbientOcclusionMode::Off,"off available");
    check(ResolveAmbientOcclusion(AmbientOcclusionMode::Gtao,{true,false}).Value()==AmbientOcclusionMode::Off,"fallback off");
    check(!ResolveAmbientOcclusion(AmbientOcclusionMode::Ssao,{false,true},false),"unsupported rejected");
    auto ssao=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Ssao);check(bool(ssao)&&ssao.Value().passes.size()==2,"ssao graph");
    bool hasOutput=false;for(const auto& resource:ssao.Value().resources)hasOutput|=resource.name=="ambient-occlusion";
    check(ssao.Value().passes[0].name=="SSAO"&&hasOutput,"single logical output");
    auto gtao=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Gtao);check(bool(gtao)&&gtao.Value().passes[0].name=="GTAO","gtao graph");
    auto off=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Off);check(bool(off)&&off.Value().passes.size()==1,"off graph");
    std::cout<<checks<<" ambient occlusion checks passed\n";}
