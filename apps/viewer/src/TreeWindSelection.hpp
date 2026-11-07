#pragma once
#include <art/asset-importers/GltfImporter.hpp>
#include <algorithm>
#include <array>
#include <map>
#include <string_view>
namespace art::viewer {
// Explicit Downtown West asset registry, not a substring/material heuristic.
inline bool IsWindTree(std::string_view name) {
    constexpr std::string_view names[]{"SM_tree_narrowleaf_a","SM_tree_narrowleaf_b","SM_tree_narrowleaf_c",
        "SM_tree_pine_a","SM_tree_pine_b","SM_tree_pine_c","sm_tree_oak_a"};
    return std::find(std::begin(names),std::end(names),name)!=std::end(names);
}
inline std::vector<std::array<float,2>> TreeWindRoots(const import::GltfImportReport& scene) {
    std::map<std::string,std::array<float,2>> bounds;
    for(const auto& p:scene.primitives)if(IsWindTree(p.mesh_name)) {
        auto [it,added]=bounds.try_emplace(p.mesh_name,std::array<float,2>{1e30f,-1e30f});
        for(std::size_t v=p.first_vertex;v<std::size_t(p.first_vertex)+p.vertex_count;++v) {
            float y=scene.positions[v*3+1];it->second[0]=std::min(it->second[0],y);it->second[1]=std::max(it->second[1],y);
        }
    }
    std::vector<std::array<float,2>> result(scene.primitives.size());
    for(std::size_t i=0;i<scene.primitives.size();++i)if(auto it=bounds.find(scene.primitives[i].mesh_name);it!=bounds.end())
        result[i]={it->second[0],std::max(0.f,it->second[1]-it->second[0])};
    return result;
}
}
