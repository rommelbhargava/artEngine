#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>
#include <string>
#include <string_view>
#include <utility>

namespace art::import {
using asset::AssetId;
using asset::AssetRegistry;
struct ThinSurfaceMaterial {
    std::array<std::filesystem::path,2> images; // transmission color (sRGB), factor (alpha)
    float factor=0;
    std::array<float,3> color{1,1,1};
    float thickness=0;
    std::array<float,3> attenuation_color{1,1,1};
    float attenuation_distance=0; // zero means no volume attenuation
};
struct MaterialOverrides {
    std::filesystem::path root;
    // Exact source-relative file path + '#' + glTF material index.
    std::vector<std::pair<std::string,ThinSurfaceMaterial>> materials;
    const ThinSurfaceMaterial* Find(std::string_view key)const noexcept {
        for(const auto& item:materials)if(item.first==key)return &item.second;
        return nullptr;
    }
};
struct GltfPrimitive {
    std::uint32_t first_index = 0, index_count = 0, first_vertex = 0, vertex_count = 0;
    // Base color, metallic/roughness, normal, occlusion, emissive image paths.
    std::array<std::filesystem::path, 5> images;
    float metallic = 1, roughness = 1, normal_scale = 1, occlusion_strength = 1;
    std::array<float, 3> emissive{};
    int alpha_mode = 0; // 0 opaque, 1 mask, 2 blend
    float alpha_cutoff = 0.5f;
    bool double_sided = false, unlit = false;
    std::string mesh_name,material_name;
    ThinSurfaceMaterial thin_surface;
};
struct GltfInstance {
    std::uint32_t primitive=0;
    std::array<float,16> world{};
};
struct GltfImportReport {
    // Populated by ImportInstancedFile. Geometry stays mesh-local and each active
    // scene node produces one instance per mesh primitive.
    std::vector<GltfInstance> instances;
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
    std::vector<float> texcoords;
    std::vector<GltfPrimitive> primitives;
    std::vector<std::string> material_override_matches;
    std::vector<std::uint32_t> indices;
};

// A synchronous CPU-only adapter. It owns no registry data after ImportFile
// returns, and never exposes cgltf declarations through this public header.
class GltfImporter {
public:
    [[nodiscard]] static Result<MaterialOverrides> ReadMaterialOverrides(const std::filesystem::path& file,const std::filesystem::path& root);
    [[nodiscard]] static Result<GltfImportReport> ImportInstancedFile(
        const std::filesystem::path& path, AssetRegistry& registry,const MaterialOverrides* overrides=nullptr);
    [[nodiscard]] static Result<GltfImportReport> ImportFile(
        const std::filesystem::path& path, AssetRegistry& registry,const MaterialOverrides* overrides=nullptr);
};
} // namespace art::import
