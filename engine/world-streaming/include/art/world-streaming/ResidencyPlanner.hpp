#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <art/rhi/Types.hpp>
#include <filesystem>
#include <map>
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
class CellCatalog {
public:
    bool Register(CellCoord cell,std::filesystem::path asset) {
        if(asset.empty()||entries_.contains(cell))return false;
        entries_.emplace(cell,std::move(asset));return true;
    }
    bool Contains(CellCoord cell)const noexcept {return entries_.contains(cell);}
    const std::filesystem::path* Find(CellCoord cell)const noexcept {
        const auto it=entries_.find(cell);return it==entries_.end()?nullptr:&it->second;
    }
    std::set<CellCoord> Cells()const {
        std::set<CellCoord> result;for(const auto& [cell,path]:entries_){(void)path;result.insert(cell);}return result;
    }
private:
    std::map<CellCoord,std::filesystem::path> entries_;
};
struct CameraRelativeOrigin { std::array<double,3> world{}; std::array<float,3> local{}; };
inline CameraRelativeOrigin RebaseCamera(std::array<double,3> camera,std::array<double,3> origin,double threshold=1024.0) {
    CameraRelativeOrigin result{origin,{0,0,0}};
    for(unsigned axis=0;axis<3;++axis) {
        if(std::abs(camera[axis]-origin[axis])>threshold)result.world[axis]=camera[axis];
        result.local[axis]=static_cast<float>(camera[axis]-result.world[axis]);
    }
    return result;
}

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

enum class LoadState { Requested, Loading, Resident, Failed, Cancelled };
struct LoadToken { std::uint64_t id{}; CellCoord cell{}; std::filesystem::path asset; LoadState state=LoadState::Requested; };
class StreamingSession {
public:
    explicit StreamingSession(CellCatalog catalog={}) : catalog_(std::move(catalog)) {}
    ResidencyPlan Update(CellCoord center,const std::set<CellCoord>& loaded,const ResidencyConfig& config={}) { const auto plan=PlanResidency(center,loaded,config,cancelled_,catalog_.Cells()); for(const auto& request:plan.loads){const auto* asset=catalog_.Find(request.cell);if(asset)requests_.push_back({next_id_++,request.cell,*asset,LoadState::Requested});} return plan; }
    bool Cancel(std::uint64_t id)noexcept {for(auto& r:requests_)if(r.id==id&&r.state==LoadState::Requested){r.state=LoadState::Cancelled;cancelled_.insert(r.cell);return true;}return false;}
    bool Begin(std::uint64_t id)noexcept {for(auto& r:requests_)if(r.id==id&&r.state==LoadState::Requested){r.state=LoadState::Loading;return true;}return false;}
    bool Complete(std::uint64_t id)noexcept {for(auto& r:requests_)if(r.id==id&&r.state==LoadState::Loading){r.state=LoadState::Resident;return true;}return false;}
    bool Fail(std::uint64_t id)noexcept {for(auto& r:requests_)if(r.id==id&&r.state==LoadState::Loading){r.state=LoadState::Failed;return true;}return false;}
    [[nodiscard]] const std::vector<LoadToken>& Requests()const noexcept{return requests_;}
    [[nodiscard]] std::size_t InFlight()const noexcept{std::size_t n=0;for(const auto&r:requests_)if(r.state==LoadState::Loading)++n;return n;}
private: CellCatalog catalog_;std::vector<LoadToken> requests_;std::set<CellCoord> cancelled_;std::uint64_t next_id_=1;
};
struct ResidencyMetrics { std::uint64_t resident_bytes{}; std::uint64_t pending_bytes{}; std::size_t load_requests{}; std::size_t evict_requests{}; std::size_t deferred_evictions{}; };
class ResidencyLedger {
public:
    bool Resident(CellCoord cell,std::uint64_t bytes) { if(resident_.contains(cell)) return false; resident_[cell]=bytes; metrics_.resident_bytes+=bytes; ++metrics_.load_requests; return true; }
    bool Evict(CellCoord cell,art::rhi::FencePoint after) { const auto it=resident_.find(cell); if(it==resident_.end()||!after)return false; pending_.push_back({cell,it->second,after}); metrics_.resident_bytes-=it->second; metrics_.pending_bytes+=it->second; resident_.erase(it); ++metrics_.evict_requests; return true; }
    std::size_t Collect(art::rhi::FencePoint completed) { std::size_t count=0; auto it=pending_.begin(); while(it!=pending_.end()){if(it->fence.queue==completed.queue&&it->fence.value<=completed.value){metrics_.pending_bytes-=it->bytes;it=pending_.erase(it);++count;}else ++it;}return count; }
    bool IsResident(CellCoord cell)const noexcept{return resident_.contains(cell);}
    [[nodiscard]] ResidencyMetrics Metrics()const noexcept{return metrics_;}
private: struct Pending{CellCoord cell;std::uint64_t bytes;art::rhi::FencePoint fence;}; std::map<CellCoord,std::uint64_t> resident_;std::vector<Pending> pending_;ResidencyMetrics metrics_{};
};}





