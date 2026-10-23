#include <art/renderer/RenderScene.hpp>
#include <art/renderer/Visibility.hpp>
#include <art/renderer/MaterialCache.hpp>
#include <cassert>
int main(){
    art::renderer::RenderScene scene;
    const float positions[] = {0,0,0, 1,0,0, 0,1,0};
    const float normals[] = {0,0,1, 0,0,1, 0,0,1};
    const std::uint32_t indices[] = {0,1,2};
    const auto first=scene.UpdateGeometry(7,positions,normals,indices); assert(first&&first.Value()); assert(scene.RebuildCount()==1);
    const auto cached=scene.UpdateGeometry(7,positions,normals,indices); assert(cached&&!cached.Value()); assert(scene.RebuildCount()==1);
    const auto changed=scene.UpdateGeometry(8,positions,normals,indices); assert(changed&&changed.Value()); assert(scene.SourceRevision()==8&&scene.RebuildCount()==2);
    art::renderer::FrustumPlanes planes{}; planes[0]={1,0,0,1}; planes[1]={-1,0,0,1}; planes[2]={0,1,0,1}; planes[3]={0,-1,0,1}; planes[4]={0,0,1,1}; planes[5]={0,0,-1,1};
    const std::array<art::renderer::VisibilityBatch,1> batches{{{0,2,0}}};
    const std::array<art::renderer::VisibilityBounds,2> bounds{{{{0,0,0},{.25f,.25f,.25f}},{{4,0,0},{.25f,.25f,.25f}}}};
    std::vector<std::uint32_t> visible; std::vector<art::renderer::VisibilityRange> ranges;
    art::renderer::SelectVisibleInstances(planes,batches,bounds,true,visible,ranges);
    assert(visible.size()==1&&visible[0]==0&&ranges[0].first==0&&ranges[0].count==1);
    art::renderer::MaterialCache materials; art::renderer::PbrMaterial material; material.metallic=.2f; material.roughness=.7f;
    const auto materialFirst=materials.Update(3,11,material); assert(materialFirst&&materialFirst.Value());
    const auto materialCached=materials.Update(3,11,material); assert(materialCached&&!materialCached.Value()&&materials.RebuildCount()==1);
    const auto materialChanged=materials.Update(3,12,material); assert(materialChanged&&materialChanged.Value()&&materials.Revision(3)==12);
    material.roughness=0; const auto invalid=materials.Update(3,13,material); assert(!invalid&&materials.Revision(3)==12);
    return 0;
}
