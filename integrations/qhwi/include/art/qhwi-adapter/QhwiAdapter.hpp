#pragma once

#include <array>
#include <filesystem>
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
// Hold RMB for raw mouse look; WASD/QE move, Shift boosts, Ctrl slows,
// wheel adjusts speed, arrows look, R resets and Escape releases capture.
[[nodiscard]] bool RunIndexedFlyGeometry(std::span<const float> vertices,
                                         std::span<const std::uint32_t> indices) noexcept;
struct PbrDraw {
    std::uint32_t first_index = 0, index_count = 0;
    std::array<std::filesystem::path, 5> images;
    bool alpha_blend = false, double_sided = false;
};
// Packed XYZ, normal XYZ, RGBA, UV, metallic/roughness/normalScale/AO,
// emissive RGB, alphaMode/cutoff (21 floats). Textures bind per draw.
[[nodiscard]] bool RunPbrGeometry(std::span<const float> vertices, std::span<const std::uint32_t> indices,
                                std::span<const PbrDraw> draws) noexcept;
[[nodiscard]] bool RunBufferRoundTrip() noexcept;

} // namespace art::qhwi_adapter
