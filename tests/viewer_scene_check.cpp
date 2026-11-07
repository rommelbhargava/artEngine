#include "SceneLoader.hpp"
#include <iostream>
int main() {
    if(!art::viewer::IsWindTree("sm_tree_oak_a")||art::viewer::IsWindTree("SM_lamps_tree_light")||art::viewer::IsWindTree("umbrella"))return 1;
    art::import::GltfImportReport report;
    report.positions={0,0,0,0,1,0,0,.4f,0,0,2,0};
    art::import::GltfPrimitive trunk,canopy;trunk.mesh_name=canopy.mesh_name="sm_tree_oak_a";
    trunk.vertex_count=2;canopy.first_vertex=2;canopy.vertex_count=2;report.primitives={trunk,canopy};
    const auto roots=art::viewer::TreeWindRoots(report);
    if(roots[0]!=std::array<float,2>{0,2}||roots[1]!=roots[0])return 2;

    if(!art::viewer::IsSkyMesh("SM_SkySphere")||!art::viewer::IsSkyMesh("Sky-Dome")||
       !art::viewer::IsSkyMesh("sky_box")||art::viewer::IsSkyMesh("Skyscraper")||art::viewer::IsSkyMesh("NeonSign"))return 1;
    const std::filesystem::path source=ART_TEST_FIXTURE_DIR,root=ART_MULTIPART_TEST_ROOT;
    for(const auto* part:{"a","b"}) {
        std::filesystem::create_directories(root/part);
        std::filesystem::copy_file(source/"instanced.gltf",root/part/"part.gltf",std::filesystem::copy_options::overwrite_existing);
        std::filesystem::copy_file(source/"texture.png",root/part/"texture.png",std::filesystem::copy_options::overwrite_existing);
    }
    std::filesystem::create_directories(root/"sky");
    std::filesystem::copy_file(source/"instanced-unlit.gltf",root/"sky"/"sky.gltf",std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(source/"texture.png",root/"sky"/"texture.png",std::filesystem::copy_options::overwrite_existing);
    auto result=art::viewer::LoadMultipartScene(root);
    if(!result){std::cerr<<result.GetError().message;return 1;}
    const auto& scene=result.Value();
    if(scene.vertices.size()!=36||scene.indices.size()!=3||scene.draws.size()!=3||scene.instances.size()!=6)return 1;
    for(const auto& draw:scene.draws)if(draw.first_index!=0||draw.instance_count!=2)return 1;
    for(unsigned group=0;group<2;++group) {
        const auto& first=scene.instances[group*2].values;
        const auto& second=scene.instances[group*2+1].values;
        if(std::abs(first[3]-1.f/6)>1e-5f||std::abs(second[3]+0.5f)>1e-5f)return 1;
        if(std::abs(first[0]-1.f/3)>1e-5f||std::abs(first[12]-0.5f)>1e-5f)return 1;
    }
    if(scene.draws[2].material[10]!=1.f)return 1;
    std::cout<<"Multipart geometry sharing, transforms, normal matrices and primitive offsets passed\n";
}
