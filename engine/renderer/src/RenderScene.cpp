#include <art/renderer/RenderScene.hpp>
#include <algorithm>
namespace art::renderer {
Result<void> RenderScene::ReplaceGeometry(std::span<const float> positions, std::span<const float> normals,
                                          std::span<const std::uint32_t> indices, std::span<const float> base_colors) {
    if (positions.empty() || positions.size() % 3 != 0 || normals.size() != positions.size() || indices.empty())
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Draw geometry requires matching packed positions, normals, and indices"});
    const auto vertex_count = positions.size() / 3;
    if (std::any_of(indices.begin(), indices.end(), [vertex_count](auto index) { return index >= vertex_count; }))
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Draw geometry index exceeds vertex count"});
    if (!base_colors.empty() && base_colors.size() != vertex_count * 4)
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Draw geometry requires one RGBA base color per vertex"});
    DrawGeometry replacement;
    if (base_colors.empty()) replacement.base_colors.assign(vertex_count * 4, 1.0f);
    else replacement.base_colors.assign(base_colors.begin(), base_colors.end());
    replacement.positions.assign(positions.begin(), positions.end());
    replacement.normals.assign(normals.begin(), normals.end());
    replacement.indices.assign(indices.begin(), indices.end());
    replacement.bounds.minimum = {positions[0], positions[1], positions[2]}; replacement.bounds.maximum = replacement.bounds.minimum;
    for (std::size_t i = 0; i < positions.size(); i += 3) for (std::size_t axis = 0; axis < 3; ++axis) {
        replacement.bounds.minimum[axis] = std::min(replacement.bounds.minimum[axis], positions[i + axis]);
        replacement.bounds.maximum[axis] = std::max(replacement.bounds.maximum[axis], positions[i + axis]);
    }
    geometry_ = std::move(replacement); ++rebuild_count_; return Result<void>::Success();
}
Result<bool> RenderScene::UpdateGeometry(std::uint64_t source_revision,
                                          std::span<const float> positions, std::span<const float> normals,
                                          std::span<const std::uint32_t> indices, std::span<const float> base_colors) {
    if (has_revision_ && source_revision == source_revision_) return Result<bool>::Success(false);
    auto updated = ReplaceGeometry(positions, normals, indices, base_colors);
    if (!updated) return Result<bool>::Failure(updated.GetError());
    source_revision_ = source_revision;
    has_revision_ = true;
    return Result<bool>::Success(true);
}
} // namespace art::renderer
