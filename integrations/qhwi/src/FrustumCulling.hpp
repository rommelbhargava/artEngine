#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
namespace art::qhwi_adapter {
struct VisibilityBounds {std::array<float,3> center{},extent{-1,-1,-1};};
using FrustumPlanes=std::array<std::array<float,4>,6>;
// Same perspective as camera.slang: x/(0.75*aspect), y/0.75, depth [near,far].
inline FrustumPlanes CameraFrustum(const std::array<float,16>& camera) {
    FrustumPlanes planes{};
    const float nearPlane=camera[7]>0?camera[7]:0.005f;
    for(unsigned p=0;p<6;++p) {
        auto& plane=planes[p];
        for(unsigned d=0;d<3;++d) {
            if(p<2)plane[d]=(p==0?1.f:-1.f)*camera[4+d]+0.75f*camera[3]*camera[12+d];
            else if(p<4)plane[d]=(p==2?1.f:-1.f)*camera[8+d]+0.75f*camera[12+d];
            else plane[d]=(p==4?1.f:-1.f)*camera[12+d];
            plane[3]-=plane[d]*camera[d];
        }
        if(p==4)plane[3]-=nearPlane;
        if(p==5)plane[3]+=camera[15]>nearPlane?camera[15]:20.f;
        const float length=std::sqrt(plane[0]*plane[0]+plane[1]*plane[1]+plane[2]*plane[2]);
        if(length>0)for(auto& value:plane)value/=length;
    }
    return planes;
}
inline VisibilityBounds TransformVisibilityBounds(const VisibilityBounds& local,std::span<const float,24> affine) {
    VisibilityBounds world;
    if(local.extent[0]<0||local.extent[1]<0||local.extent[2]<0)return world;
    for(unsigned r=0;r<3;++r) {
        world.center[r]=affine[r*4+3];world.extent[r]=0;
        for(unsigned d=0;d<3;++d) {
            world.center[r]+=affine[r*4+d]*local.center[d];
            world.extent[r]+=std::abs(affine[r*4+d])*local.extent[d];
        }
    }
    return world;
}
inline bool FrustumVisible(const FrustumPlanes& planes,const VisibilityBounds& bounds,float epsilon=1e-5f) {
    for(unsigned d=0;d<3;++d)
        if(!std::isfinite(bounds.center[d])||!std::isfinite(bounds.extent[d])||bounds.extent[d]<0)return true;
    for(const auto& plane:planes) {
        float distance=plane[3],radius=0;
        for(unsigned d=0;d<3;++d) {
            distance+=plane[d]*bounds.center[d];
            radius+=std::abs(plane[d])*bounds.extent[d];
        }
        if(distance+radius < -epsilon)return false;
    }
    return true;
}
struct VisibilityBatch {std::uint32_t first_instance=0,count=0;std::size_t first_bound=0;};
struct VisibilityRange {std::uint32_t first=0,count=0;};
inline void SelectVisibleInstances(const FrustumPlanes& planes,std::span<const VisibilityBatch> batches,
    std::span<const VisibilityBounds> bounds,bool enabled,std::vector<std::uint32_t>& ids,std::vector<VisibilityRange>& ranges) {
    ids.clear();ranges.resize(batches.size());
    for(std::size_t b=0;b<batches.size();++b) {
        const auto& batch=batches[b];
        ranges[b].first=static_cast<std::uint32_t>(ids.size());
        for(std::uint32_t i=0;i<batch.count;++i)
            if(!enabled||FrustumVisible(planes,bounds[batch.first_bound+i]))ids.push_back(batch.first_instance+i);
        ranges[b].count=static_cast<std::uint32_t>(ids.size())-ranges[b].first;
    }
}
}
