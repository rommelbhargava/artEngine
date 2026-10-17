#include <art/asset-importers/GltfImporter.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>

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
