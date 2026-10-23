#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace art::import {
using asset::AssetId;
using asset::AssetRegistry;
struct GltfPrimitive {
    std::uint32_t first_index = 0, index_count = 0, first_vertex = 0, vertex_count = 0;
    // Base color, metallic/roughness, normal, occlusion, emissive image paths.
    std::array<std::filesystem::path, 5> images;
    float metallic = 1, roughness = 1, normal_scale = 1, occlusion_strength = 1;
    std::array<float, 3> emissive{};
    int alpha_mode = 0; // 0 opaque, 1 mask, 2 blend
    float alpha_cutoff = 0.5f;
    bool double_sided = false, unlit = false;
};
struct GltfInstance {
    std::uint32_t primitive=0;
    std::array<float,16> world{};
};
enum class GltfLightType { Directional, Point, Spot };
struct GltfLight {
    GltfLightType type = GltfLightType::Point;
    std::array<float, 3> position{};
    std::array<float, 3> direction{0, 0, -1};
    std::array<float, 3> color{1, 1, 1};
    float intensity = 1;
    float range = 0;
    float inner_angle = 0;
    float outer_angle = 0;
};
struct GltfImportReport {
    // Populated by ImportInstancedFile. Geometry stays mesh-local and each active
    // scene node produces one instance per mesh primitive.
    std::vector<GltfInstance> instances;
    std::vector<GltfLight> lights;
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
    std::vector<std::uint32_t> indices;
};

// A synchronous CPU-only adapter. It owns no registry data after ImportFile
// returns, and never exposes cgltf declarations through this public header.
class GltfImporter {
public:
    [[nodiscard]] static Result<GltfImportReport> ImportInstancedFile(
        const std::filesystem::path& path, AssetRegistry& registry);
    [[nodiscard]] static Result<GltfImportReport> ImportFile(
        const std::filesystem::path& path, AssetRegistry& registry);
};
} // namespace art::import
