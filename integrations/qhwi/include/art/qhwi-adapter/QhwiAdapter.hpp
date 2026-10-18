#pragma once

#include <art/rhi/Device.hpp>
#include <functional>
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
// Backend-neutral transport, four float4 rows: position/range, linear RGB/intensity,
// normalized emission direction/cosOuter, cosInner/spotFlag/minDistanceSquared/pad.
// Positions/ranges/intensities must already use the same normalization as geometry.
struct PbrLocalLight {std::array<float,16> values{};};
static_assert(sizeof(PbrLocalLight)==64);
// Neutral transport of renderer-owned dimensions; no renderer dependency here.
struct PbrClusterGrid {std::uint32_t columns=16,rows=9,slices=24,capacity=16;};
enum class PbrFramePass { ClusterAssignment, DirectionalShadow, Scene };
struct PbrFrameResources {
    rhi::BufferHandle local_lights,lighting_constants,cluster_lists;
    rhi::TextureHandle color,depth,shadow;
};
using PbrPassRecorder=std::function<Result<void>(PbrFramePass)>;
// Synchronous composition hook. Handles and pass callbacks are borrowed only for
// this call. The adapter retains command-list submission and fence ownership.
using PbrGraphRecorder=std::function<Result<void>(rhi::ICommandList&,const PbrFrameResources&,const PbrPassRecorder&)>;
struct PbrDraw {
    std::uint32_t first_index = 0, index_count = 0;
    std::array<std::filesystem::path, 5> images;
    bool alpha_blend = false, double_sided = false;
    std::array<float,12> material{1,1,1,1,0,0,0,0,0.5f,0,0,0};
    std::uint32_t first_instance=0,instance_count=1;
    std::array<float,3> center{};
};
struct PbrInstance {
    // Three affine world rows then three inverse-transpose normal rows.
    std::array<float,24> values{1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,0,0,1,0,0,0,0,1,0};
};
// Packed XYZ, normal XYZ, RGBA, UV, metallic/roughness/normalScale/AO,
// emissive RGB, alphaMode/cutoff (21 floats). Textures bind per draw.
// An optional ClusterAssignment precedes DirectionalShadow then Scene.
// An empty span selects the baseline without clustering.
[[nodiscard]] bool RunPbrGeometry(std::span<const float> vertices, std::span<const std::uint32_t> indices,
                                std::span<const PbrDraw> draws, std::span<const PbrFramePass> passes = {}, std::span<const PbrLocalLight> lights = {}, PbrClusterGrid clusters = {}, const PbrGraphRecorder& graph = {}) noexcept;
// Mesh-local XYZ, normal XYZ, linear RGBA, UV (12 floats), shared by instances.
// World rows must already include common scene normalization.
[[nodiscard]] bool RunInstancedPbrGeometry(std::span<const float> vertices,
    std::span<const std::uint32_t> indices,std::span<const PbrDraw> draws,
    std::span<const PbrInstance> instances,std::span<const PbrFramePass> passes,
    std::span<const PbrLocalLight> lights = {}, PbrClusterGrid clusters = {}, const PbrGraphRecorder& graph = {}) noexcept;
[[nodiscard]] bool RunBufferRoundTrip() noexcept;

} // namespace art::qhwi_adapter
