#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/asset-importers/GltfImporter.hpp>
#include <art/renderer/RenderScene.hpp>
#include <art/renderer/Environment.hpp>
#include <art/renderer/ClusteredLighting.hpp>
#include <art/renderer/LocalLighting.hpp>
#include "SceneLoader.hpp"
#include "LightingGraph.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <cmath>
#include <vector>

namespace {
constexpr art::renderer::ClusterGrid PreviewGrid{};
constexpr art::qhwi_adapter::PbrClusterGrid PreviewClusterTransport{
    PreviewGrid.columns,PreviewGrid.rows,PreviewGrid.slices,PreviewGrid.capacity};
std::vector<float> MakePreviewVertices(const std::vector<float>& source, const std::vector<float>& normals, const std::vector<float>& colors) {
    if (source.empty() || normals.size() != source.size() || colors.size() != source.size() / 3 * 4) return {};
    std::array<float, 3> minimum{source[0], source[1], source[2]}, maximum = minimum;
    for (std::size_t i = 0; i < source.size(); i += 3) for (int axis = 0; axis < 3; ++axis) {
        minimum[axis] = std::min(minimum[axis], source[i + axis]); maximum[axis] = std::max(maximum[axis], source[i + axis]);
    }
    const float scale = std::max({maximum[0]-minimum[0], maximum[1]-minimum[1], maximum[2]-minimum[2], 0.001f});
    std::vector<float> preview; preview.reserve(source.size() / 3 * 10);
    for (std::size_t i=0;i<source.size();i+=3) {
        preview.push_back((source[i]-(minimum[0]+maximum[0])*.5f)/scale);
        preview.push_back((source[i+1]-(minimum[1]+maximum[1])*.5f)/scale);
        preview.push_back((source[i+2]-(minimum[2]+maximum[2])*.5f)/scale);
        preview.insert(preview.end(), normals.begin()+i, normals.begin()+i+3);
        preview.insert(preview.end(), colors.begin()+i/3*4, colors.begin()+i/3*4+4);
    }
    return preview;
}
// Explicit preview fixtures, not inferred glTF lights. Values use normalized scene units.
std::vector<art::qhwi_adapter::PbrLocalLight> PreviewLights(bool city) {
    using namespace art::renderer;
    LocalLight point,spot;spot.type=LocalLightType::Spot;
    point.color={1,0.45f,0.12f};spot.color={0.2f,0.5f,1};
    if(city) {
        point.position={-0.0695f,-0.0043f,-0.131f};point.range=.012f;point.intensity=0.000004f;point.min_distance=.0001f;
        spot.position={-0.0715f,-0.003f,-0.133f};spot.direction={0,-1,0};spot.range=.012f;spot.intensity=.000015f;spot.min_distance=.0001f;
    } else {
        point.position={-.15f,.05f,0};point.range=1;point.intensity=.15f;
        spot.position={.2f,.35f,0};spot.direction={-.2f,-1,0};spot.range=1;spot.intensity=.3f;
    }
    LocalLight area;area.type=LocalLightType::Rectangle;area.color={1,.85f,.65f};area.intensity=4;
    if(city){area.position={-.0695f,-.0035f,-.132f};area.half_u={.0015f,0,0};area.half_v={0,0,.0015f};area.range=.015f;}
    else {area.position={0,.3f,0};area.half_u={.12f,0,0};area.half_v={0,0,.12f};area.range=1;}
    const std::array source{point,spot,area};
    auto packed=PackLocalLights(source);
    std::vector<art::qhwi_adapter::PbrLocalLight> lights;
    if(packed)for(const auto& light:packed.Value())lights.push_back({light.values});
    return lights;
}

std::vector<art::qhwi_adapter::PbrLocalLight> AuthoredLights(const art::import::GltfImportReport& report) {
    using namespace art::renderer;
    std::vector<LocalLight> source;
    source.reserve(report.lights.size());
    for (const auto& authored : report.lights) {
        if (authored.type == art::import::GltfLightType::Directional) continue;
        LocalLight light;
        light.type = authored.type == art::import::GltfLightType::Spot ? LocalLightType::Spot : LocalLightType::Point;
        light.position = authored.position;
        light.direction = authored.direction;
        light.color = authored.color;
        light.intensity = std::max(0.0f, authored.intensity);
        light.range = authored.range > 0.0f ? authored.range : 100.0f;
        light.inner_angle = authored.inner_angle;
        light.outer_angle = authored.outer_angle;
        light.min_distance = 0.05f;
        if (light.type == LocalLightType::Spot && light.outer_angle <= light.inner_angle)
            light.outer_angle = std::min(1.56f, light.inner_angle + 0.01f);
        source.push_back(light);
    }
    if (source.empty()) return PreviewLights(false);
    auto packed = PackLocalLights(source);
    std::vector<art::qhwi_adapter::PbrLocalLight> lights;
    if (packed) for (const auto& light : packed.Value()) lights.push_back({light.values});
    return lights;
}
} // namespace

int main() {
    auto source=art::renderer::MakeStudioEnvironment();
    if(const char* path=std::getenv("ART_ENVIRONMENT_PATH");path&&path[0]) {
        auto loaded=art::renderer::LoadRadianceEnvironment(path);
        if(!loaded){std::cerr<<loaded.GetError().message<<": "<<path<<"\n";return 1;}
        source=std::move(loaded.Value());
        std::cout<<"HDR environment source: "<<path<<"\n";
    } else std::cout<<"HDR environment source: procedural linear studio (not scene sky)\n";
    std::cout<<"Baking diffuse irradiance, GGX mip chain, BRDF LUT...\n";
    auto baked=art::renderer::BakeEnvironment(source);
    if(!baked){std::cerr<<baked.GetError().message<<"\n";return 1;}
    auto view=[](const art::renderer::EnvironmentImage& m){return art::qhwi_adapter::PbrEnvironmentImage{m.width,m.height,m.pixels};};
    std::vector<art::qhwi_adapter::PbrEnvironmentImage> specular;
    for(const auto& mip:baked.Value().specular)specular.push_back(view(mip));
    const art::qhwi_adapter::PbrEnvironment environment{view(baked.Value().diffuse),view(baked.Value().brdf),specular};

    std::cout.setf(std::ios::unitbuf);
    art::asset::AssetRegistry registry;
    const char* scene_path = std::getenv("ART_SCENE_PATH");
    if(scene_path&&std::filesystem::is_directory(scene_path)) {
        auto scene=art::viewer::LoadMultipartScene(scene_path);
        if(!scene){std::cerr<<"Multipart load failed: "<<scene.GetError().message<<"\n";return 1;}
        auto plan=art::renderer::BuildClusteredLightingPlan(true,PreviewGrid,true,true);
        if(!plan)return 1;
        std::cout<<art::render_graph::Describe(plan.Value());
        std::vector<art::qhwi_adapter::PbrFramePass> passes;
        for(const auto& pass:plan.Value().passes)passes.push_back(pass.name=="Cluster assignment"?art::qhwi_adapter::PbrFramePass::ClusterAssignment:pass.name=="Directional shadow"?
            art::qhwi_adapter::PbrFramePass::DirectionalShadow:pass.name=="Depth prepass"?art::qhwi_adapter::PbrFramePass::DepthPrepass:pass.name=="Ambient occlusion"?art::qhwi_adapter::PbrFramePass::AmbientOcclusion:art::qhwi_adapter::PbrFramePass::Scene);
        return art::qhwi_adapter::RunInstancedPbrGeometry(scene.Value().vertices,scene.Value().indices,
            scene.Value().draws,scene.Value().instances,passes,PreviewLights(true),PreviewClusterTransport,art::viewer::MakeLightingGraphRecorder(plan.Value()),art::viewer::MakeLightingResourceFactory(plan.Value()),environment,art::viewer::MakeShadowPlanner(),art::viewer::MakeLtcTables())?0:1;
    }
    const auto imported = art::import::GltfImporter::ImportFile(
        scene_path && scene_path[0] ? std::filesystem::path{scene_path} : std::filesystem::path{ART_GLTF_FIXTURE_PATH}, registry);
    if (!imported) {
        std::cerr << "glTF import failed: " << imported.GetError().message << "\n";
        return 1;
    }
    if (imported.Value().primitive_count == 0 || imported.Value().indices.empty()) {
        std::cerr << "glTF has no drawable triangle geometry\n";
        return 1;
    }
    std::cout << "glTF loaded: " << imported.Value().primitive_count << " primitives, "
              << imported.Value().positions.size() / 3 << " vertices, "
              << imported.Value().indices.size() << " indices\n";
    if (!art::qhwi_adapter::RunDeviceProbe()) {
        std::cerr << "QHWI device probe failed\n";
        return 1;
    }
    if (!art::qhwi_adapter::RunBufferRoundTrip()) {
        std::cerr << "QHWI upload/readback validation failed\n";
        return 1;
    }
    art::renderer::RenderScene render_scene;
    const auto synchronized = render_scene.ReplaceGeometry(imported.Value().positions, imported.Value().normals, imported.Value().indices, imported.Value().base_colors);
    if (!synchronized) {
        std::cerr << "Renderer rejected glTF geometry\n";
        return 1;
    }
    const auto& geometry = render_scene.Geometry();
    const auto preview = MakePreviewVertices(geometry.positions, geometry.normals, geometry.base_colors);
    std::vector<float> pbr;
    std::vector<art::qhwi_adapter::PbrDraw> draws;
    for (const auto& primitive : imported.Value().primitives) {
        draws.push_back({primitive.first_index, primitive.index_count, primitive.images, primitive.alpha_mode == 2, primitive.double_sided});
        draws.back().material[10]=primitive.unlit?1.f:0.f;
        for (std::size_t v = primitive.first_vertex; v < primitive.first_vertex + primitive.vertex_count; ++v) {
            pbr.insert(pbr.end(), preview.begin() + v * 10, preview.begin() + v * 10 + 10);
            pbr.push_back(imported.Value().texcoords[v * 2]);
            pbr.push_back(imported.Value().texcoords[v * 2 + 1]);
            pbr.insert(pbr.end(), {primitive.metallic, primitive.roughness, primitive.normal_scale, primitive.occlusion_strength});
            pbr.insert(pbr.end(), primitive.emissive.begin(), primitive.emissive.end());
            pbr.insert(pbr.end(), {static_cast<float>(primitive.alpha_mode), primitive.alpha_cutoff});
        }
    }
    const auto lighting=art::renderer::BuildClusteredLightingPlan(true,PreviewGrid,true,true);
    if(!lighting) {std::cerr<<"Lighting graph compilation failed\n";return 1;}
    std::cout<<art::render_graph::Describe(lighting.Value());
    std::vector<art::qhwi_adapter::PbrFramePass> passes;
    for(const auto& pass:lighting.Value().passes)
        passes.push_back(pass.name=="Cluster assignment"?art::qhwi_adapter::PbrFramePass::ClusterAssignment:pass.name=="Directional shadow"?art::qhwi_adapter::PbrFramePass::DirectionalShadow:pass.name=="Depth prepass"?art::qhwi_adapter::PbrFramePass::DepthPrepass:pass.name=="Ambient occlusion"?art::qhwi_adapter::PbrFramePass::AmbientOcclusion:art::qhwi_adapter::PbrFramePass::Scene);
    const auto authoredLights = AuthoredLights(imported.Value());
    std::cout << "glTF punctual lights: " << imported.Value().lights.size()
              << " (rendered " << authoredLights.size() << ")\n";
    if (!art::qhwi_adapter::RunPbrGeometry(pbr, geometry.indices, draws,passes,authoredLights,PreviewClusterTransport,art::viewer::MakeLightingGraphRecorder(lighting.Value()),art::viewer::MakeLightingResourceFactory(lighting.Value()),environment,art::viewer::MakeShadowPlanner(),art::viewer::MakeLtcTables())) {
        std::cerr << "QHWI glTF presentation failed\n";
        return 1;
    }
    return 0;
}
