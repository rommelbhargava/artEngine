#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <art/asset-importers/GltfImporter.hpp>
#include <art/renderer/RenderScene.hpp>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <cmath>
#include <vector>

namespace {
std::vector<float> MakePreviewVertices(const std::vector<float>& source, const std::vector<float>& normals) {
    if (source.empty() || normals.size() != source.size()) return {};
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
    preview.reserve(source.size() * 2);
    for (std::size_t i = 0; i < source.size(); i += 3) {
        const float x = (source[i] - (minimum[0] + maximum[0]) * 0.5f) / scale;
        const float y = (source[i + 1] - (minimum[1] + maximum[1]) * 0.5f) / scale;
        const float z = (source[i + 2] - (minimum[2] + maximum[2]) * 0.5f) / scale;
        // Right, up and forward axes for a stable camera at (1.8, 1.1, 1.8)
        // looking at the centered glTF bounds. Keep projection CPU-side until
        // the renderer owns a uniform-buffer camera contract.
        const float view_x = 0.7071068f * x - 0.7071068f * z;
        const float view_y = -0.2815786f * x + 0.8983153f * y - 0.2815786f * z;
        const float depth = -0.6488857f * x - 0.3965160f * y - 0.6488857f * z + 2.45f;
        const float reciprocal_depth = 1.0f / std::max(depth, 0.05f);
        preview.push_back(view_x * reciprocal_depth / (0.75f * (960.0f / 540.0f)));
        preview.push_back(view_y * reciprocal_depth / 0.75f);
        preview.push_back(std::clamp((depth - 0.05f) / 4.0f, 0.0f, 1.0f));
        const float nx = normals[i];
        const float ny = normals[i + 1];
        const float nz = normals[i + 2];
        preview.push_back(0.7071068f * nx - 0.7071068f * nz);
        preview.push_back(-0.2815786f * nx + 0.8983153f * ny - 0.2815786f * nz);
        preview.push_back(-0.6488857f * nx - 0.3965160f * ny - 0.6488857f * nz);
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
    const auto synchronized = render_scene.ReplaceGeometry(imported.Value().positions, imported.Value().normals, imported.Value().indices);
    if (!synchronized) {
        std::cerr << "Renderer rejected glTF geometry\n";
        return 1;
    }
    const auto& geometry = render_scene.Geometry();
    const auto preview = MakePreviewVertices(geometry.positions, geometry.normals);
    if (!art::qhwi_adapter::RunIndexedLitGeometry(preview, geometry.indices)) {
        std::cerr << "QHWI glTF presentation failed\n";
        return 1;
    }
    return 0;
}
