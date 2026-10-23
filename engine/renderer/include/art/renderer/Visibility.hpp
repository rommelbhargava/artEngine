#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>
#include <algorithm>

namespace art::renderer {
struct VisibilityBounds { std::array<float,3> center{}; std::array<float,3> extent{-1.f,-1.f,-1.f}; };
using FrustumPlanes = std::array<std::array<float,4>,6>;
struct VisibilityBatch { std::uint32_t first_instance=0,count=0; std::size_t first_bound=0; };
struct VisibilityRange { std::uint32_t first=0,count=0; };

inline bool FrustumVisible(const FrustumPlanes& planes,const VisibilityBounds& bounds,float epsilon=1e-5f) noexcept {
    for(unsigned d=0;d<3;++d) if(!std::isfinite(bounds.center[d])||!std::isfinite(bounds.extent[d])||bounds.extent[d]<0) return true;
    for(const auto& plane:planes) {
        float distance=plane[3],radius=0;
        for(unsigned d=0;d<3;++d){distance+=plane[d]*bounds.center[d];radius+=std::abs(plane[d])*bounds.extent[d];}
        if(distance+radius < -epsilon)return false;
    }
    return true;
}

inline void SelectVisibleInstances(const FrustumPlanes& planes,std::span<const VisibilityBatch> batches,
    std::span<const VisibilityBounds> bounds,bool enabled,std::span<const std::uint8_t> active,
    std::vector<std::uint32_t>& ids,std::vector<VisibilityRange>& ranges) {
    ids.clear();ranges.resize(batches.size());
    for(std::size_t b=0;b<batches.size();++b){
        const auto& batch=batches[b];ranges[b].first=static_cast<std::uint32_t>(ids.size());
        for(std::uint32_t i=0;i<batch.count;++i){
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
} // namespace art::renderer
