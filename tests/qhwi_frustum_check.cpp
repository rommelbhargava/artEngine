#include "FrustumCulling.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace art::qhwi_adapter;
int main() {
    int checks=0;
    auto check=[&](bool ok,const char* name) {++checks;if(!ok){std::cerr<<name<<" failed\n";std::exit(1);}};
    const std::array<float,12> light{1,0,0,0,0,1,0,0,0,0,1,0};
    const std::array<VisibilityBounds,1> receivers{{{{0,0,.8f},{.1f,.1f,.05f}}}};
    const auto casterPlanes=ReceiverCasterPlanes(light,receivers);
    check(FrustumVisible(casterPlanes,{{0,0,.1f},{.01f,.01f,.01f}}),"offscreen upstream caster retained");
    check(!FrustumVisible(casterPlanes,{{.5f,0,.1f},{.01f,.01f,.01f}}),"disjoint light-space caster rejected");
    check(FrustumVisible(casterPlanes,{{.103f,0,.1f},{0,0,0}}),"PCF guard retained");
    check(FrustumVisible(ReceiverCasterPlanes(light,{}),{{.9f,0,.1f},{0,0,0}}),"empty receiver conservative fallback");
    const std::array<float,16> camera{0,0,0,2, 1,0,0,.1f, 0,1,0,0, 0,0,-1,0};
    const auto planes=CameraFrustum(camera);
    auto point=[](float x,float y,float z){return VisibilityBounds{{x,y,z},{0,0,0}};};
    check(FrustumVisible(planes,point(0,0,-1)),"center");
    for(auto p:{point(-2,0,-1),point(2,0,-1),point(0,-1,-1),point(0,1,-1),point(0,0,0),point(0,0,-21)})
        check(!FrustumVisible(planes,p),"outside each plane");
    for(auto p:{point(-1.5f,0,-1),point(1.5f,0,-1),point(0,-.75f,-1),point(0,.75f,-1),point(0,0,-.1f),point(0,0,-20)})
        check(FrustumVisible(planes,p),"touching each plane");
    check(FrustumVisible(planes,{{2,0,-1},{1,.1f,.1f}}),"intersecting box");
    auto narrow=camera;narrow[3]=1;
    check(!FrustumVisible(CameraFrustum(narrow),point(1,0,-1)),"aspect change");
    auto rotated=camera;rotated[0]=3;rotated[1]=2;rotated[2]=1;
    rotated[4]=0;rotated[6]=1;rotated[12]=1;rotated[14]=0;
    check(FrustumVisible(CameraFrustum(rotated),point(4,2,1)),"translated rotated camera");
    check(!FrustumVisible(CameraFrustum(rotated),point(2,2,1)),"rotated behind camera");
    std::mt19937 random(147);std::uniform_real_distribution<float> dist(-30,30);
    for(int i=0;i<20000;++i) {
        const float x=dist(random),y=dist(random),z=dist(random),w=-z;
        const float clipX=x/1.5f,clipY=y/.75f,clipZ=20.f/(20.f-.1f)*(w-.1f);
        const bool expected=clipX>=-w&&clipX<=w&&clipY>=-w&&clipY<=w&&clipZ>=0&&clipZ<=w;
        check(FrustumVisible(planes,point(x,y,z),0)==expected,"independent clip-space oracle");
    }
    const VisibilityBounds local{{2,-1,3},{.5f,2,1}};
    const std::array<float,24> transform{0,-2,0,7, -3,0,0,4, 0,0,.5f,-1};
    const auto world=TransformVisibilityBounds(local,transform);
    for(unsigned corner=0;corner<8;++corner)for(unsigned r=0;r<3;++r) {
        float v=transform[r*4+3];
        for(unsigned d=0;d<3;++d)v+=transform[r*4+d]*(local.center[d]+((corner&(1<<d))?1:-1)*local.extent[d]);
        check(std::abs(v-world.center[r])<=world.extent[r]+1e-5f,"rotated reflected nonuniform bounds");
    }
    check(FrustumVisible(planes,VisibilityBounds{}),"invalid bounds fail open");
    check(FrustumVisible(planes,point(std::numeric_limits<float>::quiet_NaN(),0,0)),"nonfinite bounds fail open");
    const std::vector<VisibilityBatch> batches{{10,3,0},{10,2,3},{20,0,5}};
    const std::vector<VisibilityBounds> bounds{point(0,0,-1),point(5,0,-1),point(0,0,-2),point(5,0,-1),point(0,0,-1)};
    std::vector<std::uint32_t> ids;std::vector<VisibilityRange> ranges;
    SelectVisibleInstances(planes,batches,bounds,true,ids,ranges);
    check(ids==std::vector<std::uint32_t>{10,12,11},"stable compaction and overlapping batch indices");
    check(ranges.size()==3&&ranges[0].first==0&&ranges[0].count==2&&ranges[1].first==2&&ranges[1].count==1&&ranges[2].count==0,"compacted draw ranges");
    SelectVisibleInstances(planes,batches,bounds,false,ids,ranges);
    check(ids==std::vector<std::uint32_t>{10,11,12,10,11},"disabled restores all instances");
    SelectVisibleInstances(planes,{},bounds,true,ids,ranges);
    check(ids.empty()&&ranges.empty(),"empty scene");
    const std::vector<VisibilityBatch> hidden{{0,1,0}};
    const std::vector<VisibilityBounds> outside{point(0,0,1)};
    SelectVisibleInstances(planes,hidden,outside,true,ids,ranges);
    check(ids.empty()&&ranges.size()==1&&ranges[0].count==0,"all culled");
    const std::array<float,3> origin{0,0,0},forward{0,0,-1};
    float distance=0;
    check(RayIntersectsBounds(origin,forward,{{0,0,-4},{1,1,1}},distance)&&std::abs(distance-3)<1e-5f,"ray aabb hit distance");
    check(!RayIntersectsBounds(origin,forward,{{3,0,-4},{.5f,.5f,.5f}},distance),"ray aabb miss");
    const std::vector<VisibilityBounds> selectable{point(0,0,-6),{{0,0,-3},{.5f,.5f,.5f}},{{0,0,-2},{.5f,.5f,.5f}}};
    std::vector<std::uint8_t> active{1,1,0};
    check(SelectBoundsByRay(selectable,active,origin,forward)==1,"nearest active ray selection");
    active[1]=0;
    check(SelectBoundsByRay(selectable,active,origin,forward)==0,"deleted instance excluded from selection");
    std::cout<<checks<<" frustum checks passed\n";
}
