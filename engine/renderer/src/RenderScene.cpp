#include <art/renderer/RenderScene.hpp>
#include <algorithm>
namespace art::renderer {
Result<void> RenderScene::ReplaceGeometry(std::span<const float> positions, std::span<const float> normals,
                                          std::span<const std::uint32_t> indices) {
    if (positions.empty() || positions.size() % 3 != 0 || normals.size() != positions.size() || indices.empty())
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Draw geometry requires matching packed positions, normals, and indices"});
    const auto vertex_count = positions.size() / 3;
    if (std::any_of(indices.begin(), indices.end(), [vertex_count](auto index) { return index >= vertex_count; }))
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Draw geometry index exceeds vertex count"});
    DrawGeometry replacement;
    replacement.positions.assign(positions.begin(), positions.end());
    replacement.normals.assign(normals.begin(), normals.end());
    replacement.indices.assign(indices.begin(), indices.end());
    replacement.bounds.minimum = {positions[0], positions[1], positions[2]}; replacement.bounds.maximum = replacement.bounds.minimum;
    for (std::size_t i = 0; i < positions.size(); i += 3) for (std::size_t axis = 0; axis < 3; ++axis) {
        replacement.bounds.minimum[axis] = std::min(replacement.bounds.minimum[axis], positions[i + axis]);
        replacement.bounds.maximum[axis] = std::max(replacement.bounds.maximum[axis], positions[i + axis]);
    }
    geometry_ = std::move(replacement); return Result<void>::Success();
}
} // namespace art::renderer
