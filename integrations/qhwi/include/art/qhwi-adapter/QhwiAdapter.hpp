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
// Rectangle alternative: half-U in values[8..10], half-V in [12..14], tag=2 in [15].
// Its radius includes range + half-diagonal; intensity is unchanged linear radiance.
struct PbrLocalLight {std::array<float,16> values{};};
static_assert(sizeof(PbrLocalLight)==64);
// Neutral transport of renderer-owned dimensions; no renderer dependency here.
// Two borrowed 64x64 RGBA fit tables; uploaded behind the 64 light records.
struct PbrLtcTables {std::span<const float> matrix,amplitude;};
struct PbrClusterGrid {std::uint32_t columns=16,rows=9,slices=24,capacity=16;};
// Borrowed linear RGBA32F startup data. No SDK or renderer-owned types cross here.
struct PbrEnvironmentImage {unsigned width=0,height=0;std::span<const float> pixels;};
struct PbrEnvironment {PbrEnvironmentImage diffuse,brdf;std::span<const PbrEnvironmentImage> specular;};
struct PbrShadowView {
    std::array<float,16> camera{};
    std::array<float,3> sun{},minimum{},maximum{};
    float distance=1.5f,lambda=.8f,blend=.1f;
};
struct PbrShadowPlan {std::array<std::array<float,12>,4> rows{};std::array<float,4> splits{};};
using PbrShadowPlanner=std::function<Result<PbrShadowPlan>(const PbrShadowView&)>;
enum class PbrFramePass { ClusterAssignment, DirectionalShadow, DepthPrepass, AmbientOcclusion, Scene };
struct PbrFrameResources {
    rhi::BufferHandle local_lights,lighting_constants,cluster_lists;
    rhi::TextureHandle color,depth,shadow;
    std::array<rhi::TextureHandle,3> environment{};
    rhi::TextureHandle linear_depth;
    rhi::TextureHandle ambient_occlusion;
};
using PbrPassRecorder=std::function<Result<void>(PbrFramePass)>;
// Synchronous composition hook. Handles and pass callbacks are borrowed only for
// this call. The adapter retains command-list submission and fence ownership.
using PbrGraphRecorder=std::function<Result<void>(rhi::ICommandList&,const PbrFrameResources&,const PbrPassRecorder&)>;
struct PbrOwnedBuffers {rhi::BufferHandle clusters,constants;};
struct PbrMemoryStatistics {std::uint64_t live_bytes=0,pending_bytes=0;std::size_t live_allocations=0,pending_allocations=0;};
class IPbrResourceOwner {
public:
    virtual ~IPbrResourceOwner()=default;
    virtual PbrOwnedBuffers Buffers(std::size_t slot)const noexcept=0;
    virtual Result<void> Cancel()=0;
    virtual Result<void> Retire(rhi::FencePoint after)=0;
    virtual Result<void> Collect()=0;
    virtual PbrMemoryStatistics Statistics()const noexcept=0;
};
// Factory runs synchronously before any use of its buffers. Returned owner is
// retired/collected before the resource device is destroyed, including errors.
using PbrResourceFactory=std::function<Result<std::unique_ptr<IPbrResourceOwner>>(rhi::IResourceDevice&)>;
struct PbrDraw {
    std::uint32_t first_index = 0, index_count = 0;
    std::array<std::filesystem::path, 5> images;
    bool alpha_blend = false, double_sided = false;
    std::array<float,12> material{1,1,1,1,0,0,0,0,0.5f,0,0,0};
    std::uint32_t first_instance=0,instance_count=1;
    std::array<float,3> center{};
    // App-authored classification from imported mesh names, not all unlit materials.
    bool sky_geometry=false;
    // Mesh-local Y root and full tree height; zero height means static.
    std::array<float,2> wind_root_height{};
    // RGB/factor, attenuation RGB/thickness, attenuation distance/reserved.
    std::array<std::filesystem::path,2> thin_images;
    std::array<float,12> thin_surface{1,1,1,0,1,1,1,0,0,0,0,0};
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
                                std::span<const PbrDraw> draws, std::span<const PbrFramePass> passes = {}, std::span<const PbrLocalLight> lights = {}, PbrClusterGrid clusters = {}, const PbrGraphRecorder& graph = {}, const PbrResourceFactory& resources = {}, const PbrEnvironment& environment = {}, const PbrShadowPlanner& shadows = {}, const PbrLtcTables& ltc = {}) noexcept;
// Mesh-local XYZ, normal XYZ, linear RGBA, UV (12 floats), shared by instances.
// World rows must already include common scene normalization.
[[nodiscard]] bool RunInstancedPbrGeometry(std::span<const float> vertices,
    std::span<const std::uint32_t> indices,std::span<const PbrDraw> draws,
    std::span<const PbrInstance> instances,std::span<const PbrFramePass> passes,
    std::span<const PbrLocalLight> lights = {}, PbrClusterGrid clusters = {}, const PbrGraphRecorder& graph = {}, const PbrResourceFactory& resources = {}, const PbrEnvironment& environment = {}, const PbrShadowPlanner& shadows = {}, const PbrLtcTables& ltc = {}) noexcept;
[[nodiscard]] bool RunBufferRoundTrip() noexcept;
[[nodiscard]] bool RunFrameMemoryCheck() noexcept;

} // namespace art::qhwi_adapter
