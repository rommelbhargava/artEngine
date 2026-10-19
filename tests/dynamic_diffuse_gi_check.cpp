#include <art/renderer/DynamicDiffuseGi.hpp>
#include <cstdlib>
#include <iostream>
using namespace art::renderer;
int main(){int checks=0;auto check=[&](bool ok){++checks;if(!ok)std::exit(1);};
    auto budget=EvaluateProbeVolume({{8,4,8},1,128,32});check(bool(budget));check(budget.Value().probes==256&&budget.Value().frames_per_full_update==8&&budget.Value().ray_count_per_frame==4096);
    check(!EvaluateProbeVolume({{0,4,8},1,128,32}));
    check(ResolveDiffuseGi(DiffuseGiMode::DdgiProbes,{false,false}).Value()==DiffuseGiMode::IblFallback);
    check(!ResolveDiffuseGi(DiffuseGiMode::DdgiProbes,{true,false},false));
    auto plan=BuildDiffuseGiPlan(DiffuseGiMode::DdgiProbes,{true,true});check(bool(plan)&&plan.Value().passes.size()==2&&plan.Value().passes[0].name=="DDGI probe update");
    check(BuildDiffuseGiPlan(DiffuseGiMode::IblFallback,{}).Value().passes.size()==1);
    std::cout<<checks<<" DDGI evaluation checks passed\n";}
