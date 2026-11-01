#pragma once
#include <meshoptimizer.h>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include "FrustumCulling.hpp"
#include <map>
#include <unordered_map>
#include <algorithm>
namespace art::qhwi_adapter {
struct MeshLodRange {unsigned first=0,count=0;float error=0;};
struct MeshLodChain {std::array<MeshLodRange,3> levels{};};
inline std::vector<MeshLodChain> BuildMeshLods(std::span<const float> vertices,unsigned stride,
    std::span<const unsigned> original,std::span<const PbrDraw> draws,std::vector<unsigned>& combined,bool enabled) {
    combined.assign(original.begin(),original.end());std::vector<MeshLodChain> result;
    std::map<std::pair<unsigned,unsigned>,MeshLodChain> cache;
    for(const auto& draw:draws){
        MeshLodChain chain;chain.levels.fill({draw.first_index,draw.index_count,0});
        // Preserve exact alpha silhouettes and sky proxies; they are poor simplification candidates.
        if(!enabled||stride!=12||draw.alpha_blend||draw.material[7]>.5f||draw.sky_geometry||draw.index_count<192){result.push_back(chain);continue;}
        auto key=std::make_pair(draw.first_index,draw.index_count);
        if(auto found=cache.find(key);found!=cache.end()){result.push_back(found->second);continue;}
        std::unordered_map<unsigned,unsigned> remap;std::vector<unsigned> globals,local;std::vector<float> packed;
        local.reserve(draw.index_count);
        for(unsigned i=0;i<draw.index_count;++i){unsigned global=original[draw.first_index+i];
            auto [it,inserted]=remap.emplace(global,unsigned(globals.size()));
            if(inserted){globals.push_back(global);packed.insert(packed.end(),vertices.begin()+std::size_t(global)*stride,vertices.begin()+std::size_t(global+1)*stride);}
            local.push_back(it->second);}
        const float weights[9]={.5f,.5f,.5f,1,1,1,1,1,1};
        for(unsigned level=1;level<3;++level){std::vector<unsigned> reduced(local.size());float error=0;
            const auto count=meshopt_simplifyWithAttributes(reduced.data(),local.data(),local.size(),packed.data(),globals.size(),stride*4,
                packed.data()+3,stride*4,weights,9,nullptr,(local.size()>>level)/3*3,.01f,meshopt_SimplifyLockBorder,&error);
            if(count<chain.levels[level-1].count&&count>=3&&combined.size()+count<=std::numeric_limits<unsigned>::max()){
                chain.levels[level]={unsigned(combined.size()),unsigned(count),error*meshopt_simplifyScale(packed.data(),globals.size(),stride*4)};
                for(std::size_t i=0;i<count;++i)combined.push_back(globals[reduced[i]]);
            }else chain.levels[level]=chain.levels[level-1];}
        cache.emplace(key,chain);result.push_back(chain);
    }
    return result;
}
inline unsigned ChooseMeshLod(const MeshLodChain& chain,float worldScale,float nearestZ,unsigned height,float pixelError) {
    if(nearestZ<=0||!std::isfinite(nearestZ)||!std::isfinite(worldScale))return 0;
    unsigned selected=0;
    for(unsigned l=1;l<3;++l)if(chain.levels[l].error*worldScale*float(height)/(1.5f*nearestZ)<=pixelError)selected=l;
    return selected;
}
}
