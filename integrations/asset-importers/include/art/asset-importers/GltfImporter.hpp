#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Result.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace art::import {
using asset::AssetId;
using asset::AssetRegistry;
struct GltfImportReport {
    AssetId scene;
    std::vector<AssetId> meshes;
    std::vector<AssetId> materials;
    std::vector<AssetId> textures;
    std::size_t primitive_count = 0;
    // CPU geometry is flattened for the first renderer integration. Positions
    // retain their glTF object-space values; callers choose camera transforms.
    std::vector<float> positions;
    // Packed XYZ normals aligned with positions. Missing source normals use an
    // explicit up-vector fallback so renderers can always form a shaded input.
    std::vector<float> normals;
    // Linear RGBA base-color factors expanded per vertex for the preview.
    std::vector<float> base_colors;
    std::vector<std::uint32_t> indices;
};

// A synchronous CPU-only adapter. It owns no registry data after ImportFile
// returns, and never exposes cgltf declarations through this public header.
class GltfImporter {
public:
    [[nodiscard]] static Result<GltfImportReport> ImportFile(
        const std::filesystem::path& path, AssetRegistry& registry);
};
} // namespace art::import
