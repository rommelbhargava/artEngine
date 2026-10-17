#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/asset-importers/GltfImporter.hpp>
#include <filesystem>
int main() {
    art::asset::AssetRegistry registry;
    const auto imported = art::import::GltfImporter::ImportFile(
        std::filesystem::path{ART_GLTF_FIXTURE_PATH}, registry);
    if (!imported || imported.Value().primitive_count == 0) return 1;
    return art::qhwi_adapter::RunClearFrame() ? 0 : 1;
}
