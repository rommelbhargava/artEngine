#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/asset-importers/GltfImporter.hpp>
#include <art/renderer/RenderScene.hpp>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {
std::vector<float> MakePreviewPositions(const std::vector<float>& source) {
    if (source.empty()) return {};
    std::array<float, 3> minimum{source[0], source[1], source[2]};
    std::array<float, 3> maximum = minimum;
    for (std::size_t i = 0; i < source.size(); i += 3) {
        for (int axis = 0; axis < 3; ++axis) {
            minimum[axis] = std::min(minimum[axis], source[i + axis]);
            maximum[axis] = std::max(maximum[axis], source[i + axis]);
        }
    }
    const float scale = std::max({maximum[0] - minimum[0], maximum[1] - minimum[1], maximum[2] - minimum[2], 0.001f});
    std::vector<float> preview;
    preview.reserve(source.size());
    for (std::size_t i = 0; i < source.size(); i += 3) {
        const float x = (source[i] - (minimum[0] + maximum[0]) * 0.5f) * 1.65f / scale;
        const float y = (source[i + 1] - (minimum[1] + maximum[1]) * 0.5f) * 1.65f / scale;
        const float z = (source[i + 2] - (minimum[2] + maximum[2]) * 0.5f) * 1.65f / scale;
        preview.push_back(0.78f * x + 0.45f * z);
        preview.push_back(0.72f * y - 0.20f * x - 0.35f * z);
        // Preserve a stable pseudo-camera depth so the QHWI depth attachment
        // resolves overlapping Sponza triangles instead of painter-ordering them.
        preview.push_back(std::clamp(0.5f - 0.32f * z + 0.08f * x - 0.05f * y, 0.0f, 1.0f));
    }
    return preview;
}
}

int main() {
    art::asset::AssetRegistry registry;
    const char* scene_path = std::getenv("ART_SCENE_PATH");
    const auto imported = art::import::GltfImporter::ImportFile(
        scene_path && scene_path[0] ? std::filesystem::path{scene_path} : std::filesystem::path{ART_GLTF_FIXTURE_PATH}, registry);
    if (!imported) {
        std::cerr << "glTF import failed\n";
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
    const auto synchronized = render_scene.ReplaceGeometry(imported.Value().positions, imported.Value().indices);
    if (!synchronized) {
        std::cerr << "Renderer rejected glTF geometry\n";
        return 1;
    }
    const auto& geometry = render_scene.Geometry();
    const auto preview = MakePreviewPositions(geometry.positions);
    if (!art::qhwi_adapter::RunIndexedGeometry(preview, geometry.indices)) {
        std::cerr << "QHWI glTF presentation failed\n";
        return 1;
    }
    return 0;
}
