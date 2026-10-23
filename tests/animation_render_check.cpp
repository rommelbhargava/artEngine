#include <art/animation-render/GpuSkinning.hpp>
#include <cassert>
#include <cmath>
int main(){using namespace art::animation_render;using namespace art::scene;Vertex v;v.position={1,2,3};v.weights={.5F,.5F,0,0};v.joints={0,1,0,0};std::vector<Transform> joints{{{1,0,0},{0,0,0,1},{1,1,1}},{{0,2,0},{0,0,0,1},{1,1,1}}};auto out=SkinCpu(v,joints);assert(std::abs(out.x-1.0F)<1e-5F&&std::abs(out.y-3.0F)<1e-5F&&std::abs(out.z-3.0F)<1e-5F);auto plan=BuildPlan();assert(plan);auto compiled=plan.Value().graph.Compile();assert(compiled);assert(compiled.Value().passes.size()==1);assert(compiled.Value().passes[0].name=="GPU skinning");assert(compiled.Value().passes[0].uses.size()==4);return 0;}
