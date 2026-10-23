#include <art/renderer/RenderScene.hpp>
#include <cassert>
int main(){
    art::renderer::RenderScene scene;
    const float positions[] = {0,0,0, 1,0,0, 0,1,0};
    const float normals[] = {0,0,1, 0,0,1, 0,0,1};
    const std::uint32_t indices[] = {0,1,2};
    const auto first=scene.UpdateGeometry(7,positions,normals,indices); assert(first&&first.Value()); assert(scene.RebuildCount()==1);
    const auto cached=scene.UpdateGeometry(7,positions,normals,indices); assert(cached&&!cached.Value()); assert(scene.RebuildCount()==1);
    const auto changed=scene.UpdateGeometry(8,positions,normals,indices); assert(changed&&changed.Value()); assert(scene.SourceRevision()==8&&scene.RebuildCount()==2);
    return 0;
}
