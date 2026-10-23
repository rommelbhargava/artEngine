#include <art/renderer/AmbientOcclusion.hpp>
#include <algorithm>
#include <cstdlib>
#include <iostream>
using namespace art::renderer;
int main() {int checks=0;auto check=[&](bool ok,const char* name){++checks;if(!ok){std::cerr<<name<<" failed\n";std::exit(1);}};
    check(ResolveAmbientOcclusion(AmbientOcclusionMode::Off).Value()==AmbientOcclusionMode::Off,"off available");
    check(ResolveAmbientOcclusion(AmbientOcclusionMode::Gtao,{true,false}).Value()==AmbientOcclusionMode::Off,"fallback off");
    check(!ResolveAmbientOcclusion(AmbientOcclusionMode::Ssao,{false,true},false),"unsupported rejected");
    auto ssao=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Ssao);check(bool(ssao)&&ssao.Value().passes.size()==3,"ssao graph");
    bool hasOutput=false;for(const auto& resource:ssao.Value().resources)hasOutput|=resource.name=="ambient-occlusion";
    check(ssao.Value().passes[1].name=="SSAO"&&hasOutput,"single logical output");
    check(ssao.Value().passes[0].name=="Depth prepass","shared depth producer");
    const auto& producer=ssao.Value().passes[0];const auto& consumer=ssao.Value().passes[1];
    check(std::find(consumer.dependencies.begin(),consumer.dependencies.end(),producer.id)!=consumer.dependencies.end(),"AO depends on depth");
    for(const auto& resource:ssao.Value().resources)if(resource.name=="viewer-depth")
        for(const auto& pass:ssao.Value().passes)for(const auto& use:pass.uses)if(use.resource==resource.id)
            check(use.state==art::rhi::ResourceState::DepthAttachment,"hardware depth is never sampled");
    auto gtao=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Gtao);check(bool(gtao)&&gtao.Value().passes[1].name=="GTAO","gtao graph");
    auto off=BuildAmbientOcclusionPlan(AmbientOcclusionMode::Off);check(bool(off)&&off.Value().passes.size()==3&&off.Value().passes[1].name=="AO neutral","neutral off graph");
    AmbientOcclusionHistoryKey previous{},current{}; previous.camera[12]=1.f; current.camera[12]=1.f; current.enabled=true; current.mode=AmbientOcclusionMode::Gtao;
    check(NeedsAmbientOcclusionHistoryReset(previous,current,false),"history first use");
    previous=current; check(!NeedsAmbientOcclusionHistoryReset(previous,current,true),"history stable");
    current.mode=AmbientOcclusionMode::Ssao; check(NeedsAmbientOcclusionHistoryReset(previous,current,true),"history mode change"); current.mode=previous.mode;
    current.scene_revision=1; check(NeedsAmbientOcclusionHistoryReset(previous,current,true),"history scene revision"); current.scene_revision=previous.scene_revision;
    current.camera[0]=1.f; check(NeedsAmbientOcclusionHistoryReset(previous,current,true),"history camera travel"); current.camera=previous.camera;
    current.camera[12]=-1.f; check(NeedsAmbientOcclusionHistoryReset(previous,current,true),"history camera turn");
    std::cout<<checks<<" ambient occlusion checks passed\n";}
