#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <tuple>
#include <vector>

namespace art::world_streaming {
struct CellCoord {
    std::int32_t x{}, y{}, z{};
    friend bool operator==(const CellCoord&,const CellCoord&)=default;
    friend bool operator<(const CellCoord& a,const CellCoord& b) {
        return std::tie(a.x,a.y,a.z)<std::tie(b.x,b.y,b.z);
    }
};
struct CellRequest { CellCoord cell{}; float priority{}; };
struct ResidencyPlan {
    std::vector<CellRequest> loads;
    std::vector<CellCoord> evictions;
    std::vector<CellCoord> missing;
    std::vector<CellCoord> cancelled;
    std::vector<CellCoord> unavailable;
};
struct ResidencyConfig {
    std::int32_t radius=1;
    std::size_t max_resident=64;
    std::size_t max_loads_per_update=8;
    std::size_t max_evictions_per_update=8;
};

inline ResidencyPlan PlanResidency(CellCoord center,std::set<CellCoord> loaded,
                                   const ResidencyConfig& config={},
                                   const std::set<CellCoord>& cancelled={},
                                   const std::set<CellCoord>& catalog={}) {
    ResidencyPlan result;
    if(config.radius<0||!config.max_resident)return result;
    std::vector<CellRequest> desired;
    const auto radius=static_cast<std::int64_t>(config.radius);
    for(std::int64_t z=-radius;z<=radius;++z)for(std::int64_t y=-radius;y<=radius;++y)for(std::int64_t x=-radius;x<=radius;++x) {
        const float distance=std::sqrt(float(x*x+y*y+z*z));
        desired.push_back({{center.x+static_cast<std::int32_t>(x),center.y+static_cast<std::int32_t>(y),center.z+static_cast<std::int32_t>(z)},distance});
    }
    std::sort(desired.begin(),desired.end(),[](const auto& a,const auto& b){return a.priority==b.priority?a.cell<b.cell:a.priority<b.priority;});
    if(desired.size()>config.max_resident)desired.resize(config.max_resident);
    std::set<CellCoord> wanted;for(const auto& request:desired)wanted.insert(request.cell);
    for(const auto& request:desired)if(!loaded.contains(request.cell)) {
        if(cancelled.contains(request.cell)){result.cancelled.push_back(request.cell);continue;}
        if(!catalog.empty()&&!catalog.contains(request.cell)){result.unavailable.push_back(request.cell);continue;}
        if(result.loads.size()<config.max_loads_per_update)result.loads.push_back(request);
        else result.missing.push_back(request.cell);
    }
    for(const auto& cell:loaded)if(!wanted.contains(cell)&&result.evictions.size()<config.max_evictions_per_update)result.evictions.push_back(cell);
    return result;
}
}
