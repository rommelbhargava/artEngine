#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Result.hpp>

#include <cstddef>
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
};

// A synchronous CPU-only adapter. It owns no registry data after ImportFile
// returns, and never exposes cgltf declarations through this public header.
class GltfImporter {
public:
    [[nodiscard]] static Result<GltfImportReport> ImportFile(
        const std::filesystem::path& path, AssetRegistry& registry);
};
} // namespace art::import
