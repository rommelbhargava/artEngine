#include <art/asset-importers/GltfImporter.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <cstring>

using namespace art;
using namespace art::asset;
using namespace art::import;

namespace {
std::filesystem::path Fixture(const char* name) {
    return std::filesystem::path(ART_TEST_FIXTURE_DIR) / name;
}
}

TEST_CASE("glTF importer registers ready CPU assets and dependency references", "[importer]") {
    AssetRegistry registry;
    auto imported = GltfImporter::ImportFile(Fixture("triangle.gltf"), registry);
    REQUIRE(imported);
    REQUIRE(imported.Value().textures.size() == 1);
    REQUIRE(imported.Value().materials.size() == 1);
    REQUIRE(imported.Value().meshes.size() == 1);
    REQUIRE(imported.Value().primitive_count == 1);
    REQUIRE(imported.Value().primitives.size() == 1);
    const auto& draw = imported.Value().primitives[0];
    CHECK(draw.first_index == 0);
    CHECK(draw.index_count == 3);
    CHECK(draw.first_vertex == 0);
    CHECK(draw.vertex_count == 3);
    CHECK(draw.metallic == 0.25f);
    CHECK(draw.roughness == 0.75f);
    CHECK(draw.images[0] == Fixture("texture.png"));
    CHECK(draw.images[1].empty());
    CHECK(draw.alpha_mode == 0);
    CHECK(imported.Value().texcoords == std::vector<float>{0,0,0,0,0,0});
    REQUIRE(imported.Value().base_colors == std::vector<float>{1,0,0,1, 1,0,0,1, 1,0,0,1});

    const auto texture = imported.Value().textures.front();
    const auto material = imported.Value().materials.front();
    const auto mesh = imported.Value().meshes.front();
    auto material_info = registry.Inspect(material);
    auto mesh_info = registry.Inspect(mesh);
    auto scene_info = registry.Inspect(imported.Value().scene);
    REQUIRE(material_info.Value().state == AssetState::Ready);
    REQUIRE(material_info.Value().dependencies == std::vector<AssetId>{texture});
    REQUIRE(registry.Payload(material).Value().size() == 24);
    REQUIRE(mesh_info.Value().dependencies == std::vector<AssetId>{material});
    REQUIRE(scene_info.Value().dependencies == std::vector<AssetId>{mesh});
    REQUIRE(registry.Payload(imported.Value().scene).Value().size() > 0);
}

TEST_CASE("glTF importer reports malformed and missing-buffer sources without registration", "[importer]") {
    AssetRegistry malformed_registry;
    auto malformed = GltfImporter::ImportFile(Fixture("malformed.gltf"), malformed_registry);
    REQUIRE_FALSE(malformed);
    REQUIRE(malformed.GetError().code == ErrorCode::ImportFailed);
    REQUIRE(malformed_registry.Size() == 0);

    AssetRegistry missing_registry;
    auto missing = GltfImporter::ImportFile(Fixture("missing-buffer.gltf"), missing_registry);
    REQUIRE_FALSE(missing);
    REQUIRE(missing.GetError().code == ErrorCode::ImportFailed);
    REQUIRE(missing_registry.Size() == 0);
}


TEST_CASE("glTF importer preserves PBR maps UVs and alpha mask parameters", "[importer]") {
    AssetRegistry registry;
    auto imported = GltfImporter::ImportFile(Fixture("pbr-channels.gltf"), registry);
    REQUIRE(imported);
    REQUIRE(imported.Value().primitives.size() == 1);
    const auto& draw=imported.Value().primitives[0];
    for (const auto& image : draw.images) CHECK(image == Fixture("texture.png"));
    CHECK(draw.normal_scale == 0.6f);
    CHECK(draw.occlusion_strength == 0.8f);
    CHECK(draw.emissive == std::array<float,3>{0.1f,0.2f,0.3f});
    CHECK(draw.alpha_mode == 1);
    CHECK(draw.alpha_cutoff == 0.4f);
    CHECK(draw.double_sided);
    CHECK(imported.Value().base_colors == std::vector<float>{0.5f,0,0,0.75f, 0.5f,0,0,0.75f, 0.5f,0,0,0.75f});
    CHECK(imported.Value().texcoords == std::vector<float>{0,0,1,0,0,1});
}

TEST_CASE("instanced glTF retains active nodes and local geometry with unambiguous asset names", "[importer]") {
    AssetRegistry registry;
    auto imported=GltfImporter::ImportInstancedFile(Fixture("instanced.gltf"),registry);
    REQUIRE(imported);
    const auto& scene=imported.Value();
    REQUIRE(scene.instances.size()==2);
    REQUIRE(scene.positions==std::vector<float>{0,0,0,1,0,0,0,1,0});
    CHECK(scene.instances[0].primitive==0);
    CHECK(scene.instances[0].world[12]==12);
    CHECK(scene.instances[1].world[12]==8);
    CHECK(scene.instances[0].world[0]==2);
    REQUIRE(registry.Inspect(scene.scene));
    CHECK(registry.Inspect(scene.scene).Value().state==AssetState::Ready);
    CHECK(scene.meshes.size()==1);
    CHECK(scene.materials.size()==1);
    CHECK(scene.textures.size()==1);
}

TEST_CASE("glTF unlit and emissive strength are preserved", "[importer]") {
    AssetRegistry registry;
    auto result=GltfImporter::ImportInstancedFile(Fixture("instanced-unlit.gltf"),registry);
    REQUIRE(result);
    REQUIRE(result.Value().primitives.size()==1);
    CHECK(result.Value().primitives[0].unlit);
    CHECK(result.Value().primitives[0].emissive==std::array<float,3>{0.2f,0.4f,0.6f});
}

TEST_CASE("glTF texture transform selects UV set and applies scale rotation offset", "[importer]") {
    AssetRegistry a,b;
    auto base=GltfImporter::ImportFile(Fixture("pbr-channels.gltf"),a);
    auto transformed=GltfImporter::ImportFile(Fixture("transformed-uv.gltf"),b);
    REQUIRE(base);REQUIRE(transformed);
    const auto& uv=base.Value().texcoords;const auto& out=transformed.Value().texcoords;
    REQUIRE(out.size()==uv.size());
    AssetRegistry instancedRegistry;
    auto instanced=GltfImporter::ImportInstancedFile(Fixture("transformed-uv.gltf"),instancedRegistry);
    REQUIRE(instanced);CHECK(instanced.Value().texcoords==out);
    for(std::size_t i=0;i<uv.size();i+=2){CHECK(std::abs(out[i]-(.25f-3*uv[i+1]))<.00001f);CHECK(std::abs(out[i+1]-(.5f+2*uv[i]))<.00001f);}
}

TEST_CASE("glTF thin surface uses authored properties not material names", "[importer]") {
    AssetRegistry registry;
    auto named=GltfImporter::ImportFile(Fixture("thin-name-opaque.gltf"),registry);
    REQUIRE(named);CHECK(named.Value().primitives[0].thin_surface.factor==0);
    AssetRegistry a,b;
    auto flat=GltfImporter::ImportFile(Fixture("thin-authored.gltf"),a);
    auto instanced=GltfImporter::ImportInstancedFile(Fixture("thin-authored.gltf"),b);
    REQUIRE(flat);REQUIRE(instanced);
    auto payload=a.Payload(flat.Value().materials[0]);REQUIRE(payload);REQUIRE(payload.Value().size()>28);
    std::uint32_t marker=0;std::memcpy(&marker,payload.Value().data()+24,4);CHECK(marker==0x314e4854);
    float storedFactor=0;std::memcpy(&storedFactor,payload.Value().data()+28,4);CHECK(storedFactor==.6f);
    for(const auto* report:{&flat.Value(),&instanced.Value()}){
        const auto& m=report->primitives[0].thin_surface;
        CHECK(m.images[0]==Fixture("texture.png"));CHECK(m.images[1]==Fixture("texture.png"));
        CHECK(m.factor==.6f);CHECK(m.color==std::array<float,3>{.1f,.7f,.2f});
        CHECK(m.thickness==.0002f);CHECK(m.attenuation_distance==.01f);
        CHECK(m.attenuation_color==std::array<float,3>{.5f,.8f,1});}
    auto profile=GltfImporter::ReadMaterialOverrides(Fixture("thin-profile.gltf"),Fixture(""));
    REQUIRE(profile);AssetRegistry c;
    auto overridden=GltfImporter::ImportFile(Fixture("pbr-channels.gltf"),c,&profile.Value());
    REQUIRE(overridden);CHECK(overridden.Value().primitives[0].thin_surface.factor==.6f);
    AssetRegistry d;CHECK_FALSE(GltfImporter::ImportFile(Fixture("thin-invalid.gltf"),d));
}
