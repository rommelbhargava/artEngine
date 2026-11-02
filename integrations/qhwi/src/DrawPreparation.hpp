#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
namespace art::qhwi_adapter {
// Immutable classification plus reusable visible queues. Opaque order is unchanged.
class DrawPreparation {
    std::vector<std::size_t> opaque_,transparent_,visibleOpaque_,visibleTransparent_,ordered_;
public:
    template<class IsTransparent> DrawPreparation(std::size_t count,IsTransparent alpha){
        for(std::size_t i=0;i<count;++i)(alpha(i)?transparent_:opaque_).push_back(i);
        visibleOpaque_.reserve(opaque_.size());visibleTransparent_.reserve(transparent_.size());ordered_.reserve(count);
    }
    template<class Visible,class Depth> void Update(Visible visible,Depth depth){
        visibleOpaque_.clear();visibleTransparent_.clear();ordered_.clear();
        for(auto i:opaque_)if(visible(i))visibleOpaque_.push_back(i);
        for(auto i:transparent_)if(visible(i))visibleTransparent_.push_back(i);
        std::stable_sort(visibleTransparent_.begin(),visibleTransparent_.end(),[&](auto a,auto b){return depth(a)>depth(b);});
        ordered_.insert(ordered_.end(),visibleOpaque_.begin(),visibleOpaque_.end());
        ordered_.insert(ordered_.end(),visibleTransparent_.begin(),visibleTransparent_.end());
    }
    const auto& Opaque()const{return visibleOpaque_;}
    const auto& Ordered()const{return ordered_;}
};
}
