#pragma once
#include <art/core/Result.hpp>
#include <cstdint>
#include <string>
#include <vector>
namespace art::qhwi_adapter {
struct NativeFormatSupport {
    std::string name;
    bool sampled=false,storage=false,color_attachment=false,depth_attachment=false;
    bool sample_operation=false,gather_operation=false;
};
// Native QHWI device support is distinct from the smaller shared RHI bridge and
// from implemented renderer features. No native graphics types cross this API.
struct BackendCapabilities {
    bool graphics_queue=false,compute_on_graphics_queue=false;
    bool ray_queries=false,ray_pipelines=false,mesh_shaders=false,shader_float16=false;
    bool integer_gather_tested=false,integer_gather_execution_validated=false;
    std::uint32_t max_texture_dimension_2d=0;
    std::uint64_t dedicated_video_bytes=0;
    std::vector<NativeFormatSupport> formats;
    [[nodiscard]] bool SupportsSharedDepth()const noexcept;
    [[nodiscard]] bool SupportsXeGtao()const noexcept;
};
// Windowless diagnostic. Creates/destroys a real device; no scene loading/baking.
[[nodiscard]] Result<BackendCapabilities> QueryBackendCapabilities(bool debug=false);
[[nodiscard]] std::string DescribeCapabilities(const BackendCapabilities& capabilities);
}
