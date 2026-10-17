#pragma once

#include <cstdint>
#include <span>

namespace art::qhwi_adapter {

[[nodiscard]] bool RunDeviceProbe() noexcept;
[[nodiscard]] bool RunClearFrame() noexcept;
// Positions are packed XYZ values already transformed into clip space.
[[nodiscard]] bool RunIndexedGeometry(std::span<const float> positions,
                                      std::span<const std::uint32_t> indices) noexcept;
// Vertices interleave clip-space XYZ and view-space XYZ normals.
[[nodiscard]] bool RunIndexedLitGeometry(std::span<const float> vertices,
                                         std::span<const std::uint32_t> indices) noexcept;
// Normalized object-space XYZ, normal XYZ, linear RGBA (10 floats per vertex).
// WASD/QE move, arrow keys look, R resets while the viewer has focus.
[[nodiscard]] bool RunIndexedFlyGeometry(std::span<const float> vertices,
                                         std::span<const std::uint32_t> indices) noexcept;
[[nodiscard]] bool RunBufferRoundTrip() noexcept;

} // namespace art::qhwi_adapter
