#include <art/world-streaming/ResidencyPlanner.hpp>
#include <cassert>
#include <set>
int main() {
    using namespace art::world_streaming;
    const auto first=PlanResidency({0,0,0},{},ResidencyConfig{1,64,4,4});
    assert(first.loads.size()==4&&first.missing.size()==23&&first.evictions.empty());
    std::set<CellCoord> loaded;for(const auto& request:first.loads)loaded.insert(request.cell);
    const auto moved=PlanResidency({1,0,0},loaded,ResidencyConfig{1,64,64,64});
    assert(!moved.loads.empty()&&!moved.evictions.empty());
    const auto bounded=PlanResidency({1,0,0},loaded,ResidencyConfig{1,2,1,1});
    assert(bounded.loads.size()<=1&&bounded.evictions.size()<=1);
    const auto cancelled=PlanResidency({0,0,0},{},ResidencyConfig{1,64,64,64},{{0,0,0}});
    assert(cancelled.loads.size()==26&&cancelled.cancelled.size()==1);
    const auto catalog=PlanResidency({0,0,0},{},ResidencyConfig{1,64,64,64},{},{{0,0,0}});
    assert(catalog.loads.size()==1&&catalog.unavailable.size()==26);
    return 0;
}
