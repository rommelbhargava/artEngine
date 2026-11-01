#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>
namespace art::qhwi_adapter {
struct VisibilityBounds {std::array<float,3> center{},extent{-1,-1,-1};};
using FrustumPlanes=std::array<std::array<float,4>,6>;
// Same perspective as camera.slang: x/(0.75*aspect), y/0.75, depth [near,20].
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
        if(p==5)plane[3]+=20;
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
// Conservative light-space XY restriction: keep all upstream Z casters.
// Receiver bounds include the full visible instance, with a four-texel PCF guard.
inline FrustumPlanes ReceiverCasterPlanes(const std::array<float,12>& rows,
    std::span<const VisibilityBounds> receivers) {
    FrustumPlanes p{};
    std::array<float,2> lo{1e30f,1e30f},hi{-1e30f,-1e30f};
    bool valid=!receivers.empty();
    for(const auto& b:receivers)for(unsigned axis=0;axis<2;++axis) {
        float center=rows[axis*4+3],radius=0;
        for(unsigned d=0;d<3;++d) {
            valid=valid&&std::isfinite(b.center[d])&&std::isfinite(b.extent[d])&&b.extent[d]>=0;
            center+=rows[axis*4+d]*b.center[d];radius+=std::abs(rows[axis*4+d])*b.extent[d];
        }
        lo[axis]=std::min(lo[axis],center-radius);hi[axis]=std::max(hi[axis],center+radius);
    }
    for(unsigned axis=0;axis<3;++axis) {
        for(unsigned d=0;d<4;++d){p[axis*2][d]=rows[axis*4+d];p[axis*2+1][d]=-rows[axis*4+d];}
        const float lower=axis==2?0:valid?std::max(-1.f,lo[axis]-8.f/2048):-1.f;
        const float upper=axis==2?1:valid?std::min(1.f,hi[axis]+8.f/2048):1.f;
        p[axis*2][3]-=lower;p[axis*2+1][3]+=upper;
    }
    return p;
}
inline bool RayIntersectsBounds(const std::array<float,3>& origin,const std::array<float,3>& direction,
    const VisibilityBounds& bounds,float& distance) {
    if(bounds.extent[0]<0||bounds.extent[1]<0||bounds.extent[2]<0)return false;
    float nearDistance=0,farDistance=std::numeric_limits<float>::infinity();
    for(unsigned axis=0;axis<3;++axis) {
        const float minimum=bounds.center[axis]-bounds.extent[axis],maximum=bounds.center[axis]+bounds.extent[axis];
        if(std::abs(direction[axis])<1e-7f) {
            if(origin[axis]<minimum||origin[axis]>maximum)return false;
            continue;
        }
        float first=(minimum-origin[axis])/direction[axis],last=(maximum-origin[axis])/direction[axis];
        if(first>last)std::swap(first,last);
        nearDistance=std::max(nearDistance,first);farDistance=std::min(farDistance,last);
        if(farDistance<nearDistance)return false;
    }
    distance=nearDistance;return farDistance>=0;
}
inline std::uint32_t SelectBoundsByRay(std::span<const VisibilityBounds> bounds,std::span<const std::uint8_t> active,
    const std::array<float,3>& origin,const std::array<float,3>& direction) {
    float closest=std::numeric_limits<float>::infinity();std::uint32_t selected=std::numeric_limits<std::uint32_t>::max();
    for(std::size_t index=0;index<bounds.size();++index) {
        if(!active.empty()&&(!active[index]))continue;
        float distance=0;
        if(RayIntersectsBounds(origin,direction,bounds[index],distance)&&distance<closest) {
            closest=distance;selected=static_cast<std::uint32_t>(index);
        }
    }
    return selected;
}
struct VisibilityBatch {std::uint32_t first_instance=0,count=0;std::size_t first_bound=0;};
struct VisibilityRange {std::uint32_t first=0,count=0;};
inline void SelectVisibleInstances(const FrustumPlanes& planes,std::span<const VisibilityBatch> batches,
    std::span<const VisibilityBounds> bounds,bool enabled,std::span<const std::uint8_t> active,
    std::vector<std::uint32_t>& ids,std::vector<VisibilityRange>& ranges) {
    ids.clear();ranges.resize(batches.size());
    for(std::size_t b=0;b<batches.size();++b) {
        const auto& batch=batches[b];
        ranges[b].first=static_cast<std::uint32_t>(ids.size());
        for(std::uint32_t i=0;i<batch.count;++i) {
            const auto instance=batch.first_instance+i;
            if((active.empty()||active[instance])&&(!enabled||FrustumVisible(planes,bounds[batch.first_bound+i])))ids.push_back(instance);
        }
        ranges[b].count=static_cast<std::uint32_t>(ids.size())-ranges[b].first;
    }
}
inline void SelectVisibleInstances(const FrustumPlanes& planes,std::span<const VisibilityBatch> batches,
    std::span<const VisibilityBounds> bounds,bool enabled,std::vector<std::uint32_t>& ids,std::vector<VisibilityRange>& ranges) {
    SelectVisibleInstances(planes,batches,bounds,enabled,{},ids,ranges);
}
}
