#pragma once
#include <qhwi/qhwi.h>
#include "DirectionalLighting.hpp"
#include "SceneSettings.hpp"
#include <windows.h>
#include <array>
#include <limits>
#include <vector>
namespace art::qhwi_adapter {
struct ViewerMetrics {
    float visibility_ms=0,cluster_ms=0,scene_ms=0,shadow_ms=0,cull_ms=0,depth_ms=0,ao_ms=0,composition_ms=0;
    float wind_ms=0;
    float frame_ms=0, record_ms=0, fence_ms=0, present_ms=0, gpu_ms=0;
    bool gpu_ready=false,vsync=false;
    unsigned width=0,height=0;
    std::size_t draws=0,vertices=0,triangles=0,textures=0,instances=0,submitted_triangles=0,visible_instances=0,visible_batches=0;
    std::size_t geometry_bytes=0,texture_bytes=0;
};
struct SceneEditingState {
    static constexpr std::uint32_t no_selection=std::numeric_limits<std::uint32_t>::max();
    std::uint32_t selected=no_selection;
    std::array<float,3> translation{};
    std::size_t deleted=0;
    bool translation_changed=false,delete_requested=false;
};
class PerformanceOverlay {
public:
    ~PerformanceOverlay();
    bool Initialize(qhwi::Device* device,qhwi::CommandQueue* queue,HWND window);
    void NewFrame(const ViewerMetrics& metrics,bool mouseLook,LightingControls& lighting,bool& frustumCulling,SceneEditingState& editing,const std::array<float,16>& camera,SceneSettingsStatus& settings);
    bool Upload(qhwi::CommandList* commands,std::size_t frameSlot);
    void Render(qhwi::CommandList* commands,std::size_t frameSlot);
    void DrawFogBounds(const FogControls& fog,const std::array<float,16>& camera);
    static bool HandleMessage(HWND window,UINT message,WPARAM wParam,LPARAM lParam,bool mouseLook);
    static bool WantsKeyboard();
private:
    qhwi::Device* device_=nullptr;
    bool initialized_=false,freeze_=false,panel_visible_=true;
    float dpi_=1;
    std::array<float,240> history_{};
    std::size_t cursor_=0;
    struct Slot { qre::RefCountPtr<qhwi::Buffer> vertices,indices; std::size_t vertex_capacity=0,index_capacity=0; };
    std::array<Slot,2> frames_;
    std::vector<std::byte> vertices_,indices_;
    qre::RefCountPtr<qhwi::Texture> font_;
    qre::RefCountPtr<qhwi::Sampler> sampler_;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> descriptor_layout_;
    qre::RefCountPtr<qhwi::DescriptorSet> descriptor_;
    qre::RefCountPtr<qhwi::Shader> vertex_shader_,pixel_shader_;
    qre::RefCountPtr<qhwi::PipelineLayout> layout_;
    qre::RefCountPtr<qhwi::GraphicsPipeline> pipeline_;
};
}
