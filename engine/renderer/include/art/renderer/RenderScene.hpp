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
    [[nodiscard]] Result<bool> UpdateGeometry(std::uint64_t source_revision,
                                               std::span<const float> positions, std::span<const float> normals,
                                               std::span<const std::uint32_t> indices, std::span<const float> base_colors = {});
    [[nodiscard]] const DrawGeometry& Geometry() const noexcept { return geometry_; }
    [[nodiscard]] std::uint64_t SourceRevision() const noexcept { return source_revision_; }
    [[nodiscard]] std::size_t RebuildCount() const noexcept { return rebuild_count_; }
private:
    DrawGeometry geometry_;
    std::uint64_t source_revision_{0};
    std::size_t rebuild_count_{0};
    bool has_revision_{false};
};
} // namespace art::renderer
