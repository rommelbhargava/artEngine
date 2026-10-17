#pragma once
#include <art/core/Result.hpp>
#include <array>
#include <cstdint>
#include <span>
#include <vector>
namespace art::renderer {
struct Bounds { std::array<float, 3> minimum{}, maximum{}; };
struct DrawGeometry { std::vector<float> positions; std::vector<float> normals; std::vector<float> base_colors; std::vector<std::uint32_t> indices; Bounds bounds; };
// Renderer-owned draw data. Importers supply plain CPU arrays, keeping cgltf and
// adapter types out of the renderer boundary.
class RenderScene {
public:
    [[nodiscard]] Result<void> ReplaceGeometry(std::span<const float> positions, std::span<const float> normals,
                                               std::span<const std::uint32_t> indices, std::span<const float> base_colors = {});
    [[nodiscard]] const DrawGeometry& Geometry() const noexcept { return geometry_; }
private: DrawGeometry geometry_; };
} // namespace art::renderer
