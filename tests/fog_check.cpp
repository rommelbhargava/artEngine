#include "FogVolumes.hpp"
#include <cstdlib>
#include <iostream>
using namespace art::qhwi_adapter;
int main() {
    unsigned count=0;
    auto check=[&](bool value){++count;if(!value){std::cerr<<"Fog check failed: "<<count<<'\n';std::exit(1);}};
    FogBox box;box.position={0,0,5};box.size={2,2,2};box.density=1;
    check(FogRayInterval(box,{0,0,0},{0,0,1},20)==std::array<float,2>{4,6});
    check(FogRayInterval(box,{0,0,0},{0,0,1},3)==std::array<float,2>{0,0}); // opaque wall in front
    check(FogRayInterval(box,{0,0,0},{0,0,1},5)==std::array<float,2>{4,5}); // wall in fog
    check(FogRayInterval(box,{0,0,5},{0,0,1},20)==std::array<float,2>{0,1}); // inside
    check(FogRayInterval(box,{2,0,0},{0,0,1},20)==std::array<float,2>{0,0}); // parallel miss
    check(FogRayInterval(box,{1,0,0},{0,0,1},20)==std::array<float,2>{4,6}); // on slab
    check(FogRayInterval(box,{0,0,10},{0,0,-1},20)==std::array<float,2>{4,6}); // reverse camera
    box.enabled=false;check(FogRayInterval(box,{0,0,0},{0,0,1},20)[1]==0);
    box.enabled=true;box.density=0;check(FogRayInterval(box,{0,0,0},{0,0,1},20)[1]==0);
    box.density=1;box.size[0]=0;check(FogRayInterval(box,{0,0,0},{0,0,1},20)[1]==0);
    for(float scale:{.0001f,.01f,1.f,100.f}) {
        box.position={0,0,5*scale};box.size={2*scale,2*scale,2*scale};
        const auto span=FogRayInterval(box,{0,0,0},{0,0,1},20*scale);
        check(std::abs((span[1]-span[0])/scale-2)<1e-4f);
    }
    std::cout<<count<<" fog checks passed\n";
}
