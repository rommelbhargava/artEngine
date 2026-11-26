#include "PerformanceOverlay.hpp"
#include <imgui.h>
#include <imgui_impl_win32.h>
#ifdef ART_VIEWER_TRACY
#include <tracy/Tracy.hpp>
#endif
#include <fstream>
#include <string>
#include <cstring>
#include <algorithm>
#include <cstddef>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace art::qhwi_adapter {
namespace {
std::vector<std::byte> ShaderBytes(const char* name) {
    std::ifstream input(std::string(ART_QHWI_SHADER_DIR)+"/"+name,std::ios::binary|std::ios::ate);
    if(!input)return {};
    const auto length=input.tellg();std::vector<std::byte> bytes(static_cast<std::size_t>(length));
    input.seekg(0);input.read(reinterpret_cast<char*>(bytes.data()),length);return bytes;
}
}
PerformanceOverlay::~PerformanceOverlay() {
    if(initialized_) ImGui_ImplWin32_Shutdown();
    if(ImGui::GetCurrentContext()) ImGui::DestroyContext();
}
bool PerformanceOverlay::Initialize(qhwi::Device* device,qhwi::CommandQueue* queue,HWND window) {
    device_=device;
    IMGUI_CHECKVERSION(); ImGui::CreateContext();
    auto& io=ImGui::GetIO(); io.IniFilename=nullptr;
    io.BackendRendererName="artEngine QHWI";
    io.BackendFlags|=ImGuiBackendFlags_RendererHasVtxOffset;
    dpi_=ImGui_ImplWin32_GetDpiScaleForHwnd(window);
    ImGui::StyleColorsDark();
    auto& style=ImGui::GetStyle();
    style.WindowRounding=10;style.FrameRounding=5;style.GrabRounding=5;style.TabRounding=5;
    style.WindowPadding=ImVec2(16,14);style.FramePadding=ImVec2(8,5);style.ItemSpacing=ImVec2(8,10);
    style.Colors[ImGuiCol_WindowBg]=ImVec4(.07f,.085f,.11f,1);
    style.Colors[ImGuiCol_Header]=ImVec4(.12f,.22f,.26f,1);
    style.Colors[ImGuiCol_HeaderHovered]=ImVec4(.16f,.34f,.36f,1);
    style.Colors[ImGuiCol_Button]=ImVec4(.12f,.29f,.31f,1);
    style.Colors[ImGuiCol_ButtonHovered]=ImVec4(.17f,.42f,.43f,1);
    style.Colors[ImGuiCol_CheckMark]=ImVec4(.3f,.85f,.8f,1);
    style.Colors[ImGuiCol_SliderGrab]=ImVec4(.3f,.7f,.67f,1);
    style.ScaleAllSizes(dpi_);
    ImFontConfig config;config.SizePixels=16*dpi_;
    char windowsPath[MAX_PATH]{};
    GetWindowsDirectoryA(windowsPath,MAX_PATH);
    const std::string fontPath=std::string(windowsPath)+"\\Fonts\\segoeui.ttf";
    if(!std::ifstream(fontPath).good()||!io.Fonts->AddFontFromFileTTF(fontPath.c_str(),config.SizePixels,&config))
        io.Fonts->AddFontDefault(&config);
    if(!ImGui_ImplWin32_Init(window))return false;
    initialized_=true;
    unsigned char* pixels=nullptr;int width=0,height=0;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    font_=device->createTexture(qhwi::TextureDesc().setWidth(width).setHeight(height).setFormat(qhwi::Format::eRgba8Unorm)
        .setUsage(qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
    if(!font_)return false;
    auto upload=device->createCommandList(queue,{.name="ImGui font upload",.supportsAutomaticBarriers=true});
    if(!upload)return false;
    upload->begin();upload->beginTransferPass();
    upload->updateTexture(font_.Get(),0,0,pixels,width*4,std::size_t(width)*height*4);
    upload->endTransferPass();upload->end();
    qhwi::CommandList* commands[]{upload.Get()};queue->executeCommandLists(1,commands);queue->waitForIdle();
    io.Fonts->SetTexID(static_cast<ImTextureID>(1));
    sampler_=device->createSampler(qhwi::SamplerDesc().setAllFilters(qhwi::Filter::eLinear));
    descriptor_layout_=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addTexture(0,qhwi::ShaderStage_Pixel).addSampler(0,qhwi::ShaderStage_Pixel));
    if(!sampler_||!descriptor_layout_)return false;
    descriptor_=device->createDescriptorSet(qhwi::DescriptorSetDesc(descriptor_layout_.Get()).addTexture(0,font_.Get()).addSampler(0,sampler_.Get()));
    layout_=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(descriptor_layout_.Get())
        .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Vertex,.size=16}));
    const auto vs=ShaderBytes("overlay_vs.dxil"),ps=ShaderBytes("overlay_ps.dxil");
    if(vs.empty()||ps.empty()||!descriptor_||!layout_)return false;
    vertex_shader_=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"),vs.data(),vs.size());
    pixel_shader_=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"),ps.data(),ps.size());
    qhwi::VertexInputState input;
    input.vertexInputAttributeDescriptions.push_back({.semanticName="POSITION",.format=qhwi::Format::eRg32Float,.offset=offsetof(ImDrawVert,pos),.stride=sizeof(ImDrawVert)});
    input.vertexInputAttributeDescriptions.push_back({.semanticName="TEXCOORD",.format=qhwi::Format::eRg32Float,.offset=offsetof(ImDrawVert,uv),.stride=sizeof(ImDrawVert)});
    input.vertexInputAttributeDescriptions.push_back({.semanticName="COLOR",.format=qhwi::Format::eRgba8Unorm,.offset=offsetof(ImDrawVert,col),.stride=sizeof(ImDrawVert)});
    qhwi::BlendState blend;
    blend.colorAttachmentBlendStates.push_back({.enableBlend=true,.srcColorBlendFactor=qhwi::BlendFactor::eSrcAlpha,
        .dstColorBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha,.srcAlphaBlendFactor=qhwi::BlendFactor::eOne,
        .dstAlphaBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha});
    pipeline_=device->createGraphicsPipeline(qhwi::GraphicsPipelineDesc().setLayout(layout_).setVertexShader(vertex_shader_).setPixelShader(pixel_shader_)
        .setVertexInputState(input).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList).setRasterizerState({.cullMode=qhwi::CullMode::eNone})
        .setBlendState(blend).setDepthStencilState({.enableDepthTest=false,.enableDepthWrite=false})
        .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm}).setDepthStencilFormat(qhwi::Format::eD32Float));
    return bool(vertex_shader_&&pixel_shader_&&pipeline_);
}
namespace {
void DrawGpuTaskBar(const ViewerMetrics& m,float rayMs,float dpi) {
    if(!m.gpu_ready||m.gpu_ms<=0){ImGui::TextDisabled("GPU task breakdown: waiting for timestamps");return;}
    struct Task {const char* name;float ms;ImU32 color;};
    Task tasks[]{
        {"Wind + AS",m.wind_ms,IM_COL32(100,175,125,255)},
        {"Depth",m.depth_ms,IM_COL32(65,145,235,255)},
        {"AO",m.ao_ms,IM_COL32(170,110,230,255)},
        {"Clusters",m.cluster_ms,IM_COL32(65,200,180,255)},
        {"Sun shadows",m.shadow_ms,IM_COL32(235,175,65,255)},
        {"Rays",rayMs,IM_COL32(235,100,115,255)},
        {"Occlusion",m.visibility_ms,IM_COL32(100,190,85,255)},
        {"PBR",std::max(0.f,m.scene_ms-m.composition_ms),IM_COL32(70,195,230,255)},
        {"Fog / sky / UI",m.composition_ms,IM_COL32(220,140,85,255)},
        {"Other",0,IM_COL32(105,115,130,255)}};
    float sum=0;for(auto& t:tasks){if(!std::isfinite(t.ms)||t.ms<0)t.ms=0;sum+=t.ms;}
    tasks[std::size(tasks)-1].ms=std::max(0.f,m.gpu_ms-sum);
    const float total=std::max(sum,m.gpu_ms);
    ImGui::Text("GPU tasks  %.2f ms",m.gpu_ms);
    const ImVec2 start=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x,height=22*dpi;
    ImGui::InvisibleButton("GpuTaskBar",ImVec2(width,height));
    auto* draw=ImGui::GetWindowDrawList();float x=start.x;
    draw->AddRectFilled(start,ImVec2(start.x+width,start.y+height),IM_COL32(45,50,58,255));
    for(const auto& t:tasks){const float end=x+width*t.ms/total;
        if(end>x){draw->AddRectFilled(ImVec2(x,start.y),ImVec2(end,start.y+height),t.color);
            const auto size=ImGui::CalcTextSize(t.name);
            if(end-x>size.x+8*dpi)draw->AddText(ImVec2(x+4*dpi,start.y+(height-size.y)*.5f),IM_COL32(15,20,25,255),t.name);
        }
        x=end;}
    if(ImGui::IsItemHovered()){
        ImGui::BeginTooltip();
        for(const auto& t:tasks){ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(t.color),"%s",t.name);ImGui::SameLine(150*dpi);ImGui::Text("%.3f ms  %.1f%%",t.ms,100.f*t.ms/total);}
        ImGui::TextUnformatted("GPU time only; CPU and GPU overlap. Samples are delayed.");
        ImGui::EndTooltip();
    }
}
}

void PerformanceOverlay::NewFrame(const ViewerMetrics& m,bool mouseLook,LightingControls& lighting,bool& frustumCulling,SceneEditingState& editing,const std::array<float,16>& camera,SceneSettingsStatus& settings) {
    auto& io=ImGui::GetIO();
    if(mouseLook)io.ConfigFlags|=ImGuiConfigFlags_NoMouseCursorChange;
    else io.ConfigFlags&=~ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
    if(!freeze_) {history_[cursor_]=m.frame_ms;cursor_=(cursor_+1)%history_.size();}
    if(ImGui::IsKeyPressed(ImGuiKey_F1,false)&&!io.WantTextInput)panel_visible_=!panel_visible_;
    if(panel_visible_) {
        const float width=std::min(440*dpi_,std::max(280.f,io.DisplaySize.x-24*dpi_));
        ImGui::SetNextWindowPos(ImVec2(std::max(12*dpi_,io.DisplaySize.x-width-12*dpi_),16*dpi_),ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(width,std::min(820*dpi_,io.DisplaySize.y-32*dpi_)),ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(.97f);
        const bool expanded=ImGui::Begin("artEngine | Scene studio",&panel_visible_);
        if(expanded) {
            ImGui::TextColored(ImVec4(.3f,.85f,.8f,1),"SCENE STUDIO");
            ImGui::Text("%.0f FPS   |   %.1f ms/frame",io.Framerate,1000.f/std::max(1.f,io.Framerate));
            ImGui::SameLine();ImGui::TextDisabled("%u x %u",m.width,m.height);
            DrawGpuTaskBar(m,lighting.ray.lighting_ms,dpi_);
            ImGui::Separator();
            if(ImGui::BeginTabBar("Workspaces",ImGuiTabBarFlags_FittingPolicyScroll)) {
                if(ImGui::BeginTabItem("Scene")) {
                    ImGui::BeginChild("SceneContent",ImVec2(0,-72*dpi_));
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*.52f);
    if(ImGui::CollapsingHeader("Selected object",ImGuiTreeNodeFlags_DefaultOpen)) {
        if(editing.selected==SceneEditingState::no_selection) {
            ImGui::TextWrapped("Left-click an object in the viewport to move or remove it.");
        } else {
            ImGui::Text("Instance: %u",editing.selected);
            if(ImGui::DragFloat3("Position",editing.translation.data(),.01f))editing.translation_changed=true;
            if(ImGui::Button("Delete selected")||(!io.WantTextInput&&ImGui::IsKeyPressed(ImGuiKey_Delete,false)))editing.delete_requested=true;
            ImGui::SameLine();
            if(ImGui::Button("Clear selection"))editing.selected=SceneEditingState::no_selection;
        }
        ImGui::Text("Removed this session: %zu",editing.deleted);
        ImGui::TextWrapped("Object edits apply to this session only.");
    }
    if(ImGui::CollapsingHeader("Camera controls")) {
        ImGui::TextUnformatted("RMB look | WASD fly | Q/E height\nShift boost | Ctrl slow | Wheel speed | R reset");
    }
    if(ImGui::CollapsingHeader("Saved preferences")) {
        ImGui::TextWrapped("%s",settings.path.empty()?"No scene settings file":settings.path.c_str());
        if(settings.failed)ImGui::TextColored(ImVec4(1,.35f,.2f,1),"%s",settings.message.c_str());
        else ImGui::TextWrapped("%s",settings.dirty?"Unsaved changes; autosave pending":settings.message.c_str());
        ImGui::BeginDisabled(!settings.enabled||settings.blocked);
        if(ImGui::Button("Save settings now"))settings.save_requested=true;
        ImGui::EndDisabled();
    }
                    ImGui::PopItemWidth();ImGui::EndChild();ImGui::EndTabItem();
                }
                if(ImGui::BeginTabItem("Lighting")) {
                    ImGui::BeginChild("LightingContent",ImVec2(0,-72*dpi_));
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*.52f);
    if(ImGui::CollapsingHeader("Sunlight",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Sun shadows",&lighting.shadows);
        if(lighting.cascades&&ImGui::TreeNode("Advanced raster shadows")){
            ImGui::Checkbox("Cache stable shadow atlas",&lighting.shadow_cache);
            ImGui::Checkbox("Cull shadow casters",&lighting.caster_culling);
            ImGui::Checkbox("Show cascade regions",&lighting.cascade_debug);
            ImGui::SliderFloat("Shadow distance",&lighting.shadow_distance,.05f,3.f,"%.3f");
            ImGui::SliderFloat("Cascade split lambda",&lighting.split_lambda,0,1);
            ImGui::SliderFloat("Cascade blend",&lighting.cascade_blend,0,.3f);
            ImGui::Text("Shadow casters: %zu in %zu batches; cache %s",lighting.shadow_casters,lighting.shadow_batches,lighting.shadow_cache_hit?"hit":"miss");
            ImGui::TreePop();
        }
        if(ImGui::Checkbox(lighting.sun_animation?"Pause sun trajectory":"Play sun trajectory",&lighting.sun_animation)&&lighting.sun_animation) {
            lighting.sun_phase=(lighting.azimuth+180.f)*.01745329252f;
        }
        ImGui::SliderFloat("Sun cycle (seconds)",&lighting.sun_day_seconds,30,600,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::BeginDisabled(lighting.sun_animation);
        ImGui::SliderFloat("Sun azimuth",&lighting.azimuth,-180,180,"%.1f deg");
        ImGui::SliderFloat("Sun elevation",&lighting.elevation,5,90,"%.1f deg");
        ImGui::EndDisabled();
        ImGui::SliderFloat("Sun intensity",&lighting.intensity,0,10);
        if(!lighting.ibl)ImGui::SliderFloat("Ambient preview",&lighting.ambient,0,0.4f);
        ImGui::SliderFloat("Shadow bias",&lighting.bias,0.00005f,0.005f,"%.5f");
        ImGui::TextWrapped("Sun direction changes surface shadows and rays in the fog.");
    }
    if(ImGui::CollapsingHeader("Environment light")) {
        ImGui::Checkbox("Environment lighting",&lighting.ibl);
        ImGui::SliderFloat("Environment rotation",&lighting.environment_rotation,-180,180,"%.1f deg");
        ImGui::SliderFloat("Environment exposure",&lighting.environment_exposure,-10,10,"%.1f EV");
        ImGui::TextWrapped("Changes ambient illumination and environment reflections. Sky appearance is controlled in Atmosphere.");
    }
    if(ImGui::CollapsingHeader("Ray-traced shadows and reflections")) {
        auto& rt=lighting.ray;
        ImGui::TextWrapped("%s",rt.status.c_str());
        ImGui::Text("Surface ray lighting GPU: %.3f ms",rt.lighting_ms);
        ImGui::BeginDisabled(!rt.available);
        ImGui::Checkbox("Ray traced sun shadows",&rt.shadows);
        ImGui::Checkbox("Ray traced GGX reflections",&rt.reflections);
        ImGui::Checkbox("Ray traced volume shadows",&rt.volume_shadows);
        ImGui::SliderInt("Reflection ray samples",&rt.reflection_samples,1,8,"%d",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("RT reflection gain",&rt.reflection_gain,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::TreeNode("Advanced ray settings")) {
        ImGui::SliderFloat("RT ray distance",&rt.distance,.01f,20,"%.3f",ImGuiSliderFlags_Logarithmic|ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("RT ray bias",&rt.bias,.000001f,.01f,"%.6f",ImGuiSliderFlags_Logarithmic|ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("Volume ray stride",&rt.volume_stride,1,16,"%d",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TreePop();
        }
        ImGui::EndDisabled();
        ImGui::TextWrapped("More reflection samples improve rough surfaces at a higher GPU cost. Rough reflections are not denoised yet.");
    }
    if(ImGui::CollapsingHeader("Ambient occlusion")) {
        int mode=static_cast<int>(lighting.ambient_occlusion);
        const char* choices[]{"Off","SSAO"};
        if(ImGui::Combo("AO method",&mode,choices,2))lighting.ambient_occlusion=static_cast<AmbientOcclusionRequest>(mode);
        ImGui::Text("Sampled scene depth: %s",lighting.sampled_depth_available?"available":"unsupported");
        ImGui::SliderFloat("AO radius",&lighting.ao_radius,.0001f,.5f,"%.4f",ImGuiSliderFlags_Logarithmic);
        ImGui::SliderFloat("AO strength",&lighting.ao_strength,0,4);
        ImGui::SliderFloat("AO bias",&lighting.ao_bias,.00001f,.01f,"%.5f",ImGuiSliderFlags_Logarithmic);
        ImGui::Checkbox("AO only",&lighting.ao_debug);
        ImGui::TextWrapped("Adds contact shading to indirect light. Use AO only to inspect the effect.");
    }
    if(ImGui::CollapsingHeader("Local lights")) {
        ImGui::Text("Demo point/spot lights: %zu / 64",lighting.local_count);
        ImGui::Text("Rectangle emitters: %zu",lighting.area_count);
        ImGui::Checkbox("LTC area lights",&lighting.local_areas);
        ImGui::Checkbox("Point lights",&lighting.local_points);
        ImGui::Checkbox("Spot lights",&lighting.local_spots);
        if(lighting.cluster_available)ImGui::Checkbox("GPU clustered lighting",&lighting.clustered);
        ImGui::SliderFloat("Local light gain",&lighting.local_gain,0,10);
        ImGui::TextWrapped("Adjust the brightness and types of local lights. Local lights do not cast shadows yet.");
    }
                    ImGui::PopItemWidth();ImGui::EndChild();ImGui::EndTabItem();
                }
                if(ImGui::BeginTabItem("Atmosphere")) {
                    ImGui::BeginChild("AtmosphereContent",ImVec2(0,-72*dpi_));
        if(ImGui::CollapsingHeader("Tree wind")) {
            ImGui::Text("Animated tree vertices: %zu",lighting.wind.vertices);
            ImGui::BeginDisabled(lighting.wind.vertices==0);
            ImGui::Checkbox("Enable tree wind",&lighting.wind.enabled);
            ImGui::Checkbox("Pause wind",&lighting.wind.paused);
            ImGui::SliderFloat("Sway strength",&lighting.wind.strength,0,.08f,"%.3f");
            ImGui::SliderFloat("Wind speed",&lighting.wind.speed,0,5,"%.2f");
            ImGui::SliderFloat("Tree-local direction",&lighting.wind.direction,-180,180,"%.0f deg");
            ImGui::EndDisabled();
            ImGui::TextWrapped("Roots stay fixed. Shared tree meshes sway together; shadows and reflections use the deformed geometry.");
        }
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*.52f);
    if(ImGui::CollapsingHeader("Fog volumes",ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& fog=lighting.fog;
        ImGui::Checkbox("Fog enabled",&fog.enabled);
        ImGui::Text("%u / %u fog boxes",fog.count,FogControls::capacity);
        ImGui::DragFloat("Placement distance",&fog.placement_distance,.0001f,.0001f,20.f,"%.4f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::BeginDisabled(!lighting.sampled_depth_available||fog.count==FogControls::capacity);
        if(ImGui::Button("Add fog cube ahead"))fog.add_requested=true;
        ImGui::EndDisabled();
        if(!lighting.sampled_depth_available)ImGui::TextWrapped("Fog requires the depth prepass. Restart with ART_DEPTH_PREPASS=1.");
        if(fog.count) {
            for(unsigned i=0;i<fog.count;++i) {
                ImGui::PushID(int(i));
                if(ImGui::Selectable(("Fog box "+std::to_string(i+1)).c_str(),fog.selected==i))fog.selected=i;
                ImGui::PopID();
            }
            auto& box=fog.boxes[fog.selected];
            ImGui::Checkbox("Box enabled",&box.enabled);
            ImGui::DragFloat3("Fog position",box.position.data(),.0001f,0,0,"%.5f");
            ImGui::DragFloat3("Fog size",box.size.data(),.0001f,.00001f,40.f,"%.5f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragFloat("Fog density",&box.density,1.f,0,100000.f,"%.1f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::ColorEdit3("Fog color",box.color.data());
            if(ImGui::Button("Move fog ahead"))fog.place_requested=true;
            ImGui::SameLine();
            if(ImGui::Button("Delete fog box")) {
                for(unsigned i=fog.selected+1;i<fog.count;++i)fog.boxes[i-1]=fog.boxes[i];
                --fog.count;fog.selected=0;
            }
        }
        ImGui::Checkbox("Show fog bounds",&fog.show_bounds);
        if(ImGui::TreeNode("Scattering, quality and debug")) {
        ImGui::SliderInt("Fog march steps",&fog.steps,16,128);
        ImGui::SliderFloat("Fog ambient",&fog.ambient,0,1);
        ImGui::SliderFloat("Fog sunlight",&fog.sun_gain,0,10);
        ImGui::SliderFloat("Fog anisotropy",&fog.anisotropy,-.8f,.8f);
        ImGui::Checkbox("Volumetric sun shadows",&fog.sun_shadows);
        ImGui::SliderFloat("Fog shadow softness",&fog.shadow_softness,0,24,
            lighting.ray.ready&&lighting.ray.volume_shadows?"%.1f":"%.1f texels",ImGuiSliderFlags_AlwaysClamp);
        const char* fogViews[]{"Composite","Scattering only","Transmittance"};
        ImGui::Combo("Fog debug view",&fog.debug_view,fogViews,3);
        ImGui::TextWrapped("Softness filters fine leaf shadows only in fog. Scattering only hides scene textures; transmittance shows fog thickness. AO-only debug takes priority.");
            ImGui::TreePop();
        }
        ImGui::TextWrapped("Fog uses ray-traced shadows when enabled, otherwise raster shadows. Increase anisotropy to strengthen shafts toward the sun. Fog boxes save with scene preferences.");
    }
    if(ImGui::CollapsingHeader("Sky and clouds")) {
        auto& sky=lighting.sky;
        ImGui::Checkbox("Atmospheric sky",&sky.enabled);
        ImGui::Checkbox("Replace imported sky meshes",&sky.replace_imported);
        if(!lighting.sampled_depth_available)ImGui::TextWrapped("Sky requires the shared depth prepass.");
        ImGui::SliderFloat("Sky exposure",&sky.exposure,.1f,5.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        const char* skyModels[]{"Single-scattering atmosphere","Neural sky (MLDSM)"};
        ImGui::Combo("Sky model",&sky.model,skyModels,2);
        if(sky.model==1) {
            ImGui::SliderFloat("Neural haze (turbidity)",&sky.turbidity,1,6,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextWrapped("Trained clear-sky dome at 100 m altitude. Sun direction and exposure stay live. Clouds remain ray marched; environment lighting is separate.");
        }
        ImGui::BeginDisabled(sky.model==1);
        ImGui::SliderFloat("Rayleigh scattering",&sky.rayleigh,0,3,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Mie haze",&sky.mie,0,4,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        ImGui::Checkbox("Volumetric clouds",&sky.clouds);
        ImGui::Checkbox("Cloud self shadows",&sky.cloud_shadows);
        ImGui::SliderFloat("Cloud coverage",&sky.coverage,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Cloud density",&sky.density,0,10,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat("Cloud base (m)",&sky.base_height,10,100,12000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat("Cloud thickness (m)",&sky.thickness,10,100,6000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Cloud frequency",&sky.scale,.1f,3,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("Cloud march steps",&sky.steps,16,192,"%d",ImGuiSliderFlags_AlwaysClamp);
        ImGui::Checkbox("Blue-noise cloud sampling",&sky.cloud_blue_noise);
        ImGui::SliderFloat("Cloud wind (m/s)",&sky.wind_speed,0,60,"%.1f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Cloud wind direction",&sky.wind_angle,-180,180,"%.0f deg",ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat(sky.model==1?"Cloud observer altitude (m)":"Sky observer altitude (m)",&sky.observer_height,10,1,20000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat("Sky meters per scene unit",&sky.meters_per_unit,10,1,100000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextWrapped("Sun direction comes from Lighting. Environment illumination is adjusted separately.");
    }
                    ImGui::PopItemWidth();ImGui::EndChild();ImGui::EndTabItem();
                }
                if(ImGui::BeginTabItem("Performance")) {
                    ImGui::BeginChild("PerformanceContent",ImVec2(0,-72*dpi_));
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*.52f);
    ImGui::Text("%u x %u | QHWI / Slang",m.width,m.height);
    ImGui::Text("VSync: %s",m.vsync?"ON (refresh capped)":"OFF (uncapped)");
    ImGui::Text("%.1f FPS | %.2f ms/frame",io.Framerate,1000.f/std::max(1.f,io.Framerate));
    ImGui::PlotLines("Frame ms",history_.data(),int(history_.size()),int(cursor_),nullptr,0,50,ImVec2(0,80*dpi_));
    ImGui::Checkbox("Freeze chart",&freeze_);
    ImGui::Separator();
    ImGui::Text("CPU record:       %7.3f ms",m.record_ms);
    ImGui::Text("CPU fence wait:   %7.3f ms",m.fence_ms);
    ImGui::Text("CPU present call: %7.3f ms",m.present_ms);
    if(m.gpu_ready)ImGui::Text("GPU whole frame:       %7.3f ms",m.gpu_ms);
    else ImGui::TextUnformatted("GPU whole frame: waiting for timestamp sample");
    ImGui::Text("GPU directional shadow: %7.3f ms",m.shadow_ms);
    ImGui::Text("GPU cluster assignment: %.3f ms",m.cluster_ms);
    ImGui::Text("GPU scene + overlay: %.3f ms",m.scene_ms);
    ImGui::Text("GPU depth / AO: %.3f / %.3f ms",m.depth_ms,m.ao_ms);
    ImGui::Text("GPU fog + sky + UI: %.3f ms",m.composition_ms);
    ImGui::TextWrapped("Timings are up to two frames delayed. Scene includes composition; do not add nested timings to the whole-frame total.");
    ImGui::Separator();
    ImGui::Checkbox("Frustum culling",&frustumCulling);
    ImGui::Text("Visible instances: %zu / %zu",m.visible_instances,m.instances);
    ImGui::Text("Visible batches: %zu / %zu",m.visible_batches,m.draws);
    ImGui::Text("CPU culling: %.3f ms",m.cull_ms);
    ImGui::TextWrapped("Camera culling only. Offscreen shadow casters are retained.");
    ImGui::Text("Unique triangles: %zu",m.triangles);
    ImGui::Text("Submitted triangles: %zu",m.submitted_triangles);
    ImGui::Text("Vertices: %zu | material textures: %zu",m.vertices,m.textures);
    ImGui::Text("Geometry: %.1f MiB | textures: %.1f MiB",m.geometry_bytes/1048576.,m.texture_bytes/1048576.);
    ImGui::TextWrapped("Memory values estimate resource payloads, not driver VRAM usage.");
    ImGui::Separator();
#ifdef ART_VIEWER_TRACY
    ImGui::Text("Tracy: %s",TracyIsConnected ? "connected" : "ready (localhost:8086)");
    ImGui::TextWrapped("Open the Tracy profiler application to connect. This address is not a web page.");
#else
    ImGui::TextUnformatted("Tracy: disabled in this build");
#endif
                    ImGui::PopItemWidth();ImGui::EndChild();ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
            ImGui::Separator();
            ImGui::TextColored(settings.failed?ImVec4(1,.45f,.3f,1):ImVec4(.55f,.75f,.7f,1),"%s",
                settings.failed||settings.blocked?"Settings need attention":!settings.enabled?"Autosave off":settings.dirty?"Saving changes...":"Autosave ready");
            ImGui::TextDisabled("RMB + WASD: fly   |   F1: hide controls");
        }
        ImGui::End();
    } else {
        ImGui::SetNextWindowPos(ImVec2(12*dpi_,12*dpi_),ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(.8f);
        ImGui::Begin("Viewer HUD",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings);
        ImGui::Text("%.0f FPS",io.Framerate);ImGui::SameLine();
        if(ImGui::Button("Show controls (F1)"))panel_visible_=true;
        ImGui::End();
    }
    auto& fog=lighting.fog;
    if(fog.add_requested&&fog.count<FogControls::capacity) {
        fog.selected=fog.count++;fog.boxes[fog.selected]=FogBox{};
        fog.boxes[fog.selected].size.fill(fog.placement_distance);
        fog.boxes[fog.selected].density=1.5f/fog.placement_distance;
        fog.place_requested=true;
    }
    if(fog.place_requested&&fog.count)for(unsigned a=0;a<3;++a)
        fog.boxes[fog.selected].position[a]=camera[a]+camera[12+a]*fog.placement_distance;
    fog.add_requested=fog.place_requested=false;
    DrawFogBounds(fog,camera);ImGui::Render();
}
bool PerformanceOverlay::Upload(qhwi::CommandList* cmd,std::size_t slotIndex) {
    auto* data=ImGui::GetDrawData();if(!data||data->TotalVtxCount<=0)return true;
    auto& slot=frames_[slotIndex];
    const auto vb=std::size_t(data->TotalVtxCount)*sizeof(ImDrawVert),ib=std::size_t(data->TotalIdxCount)*sizeof(ImDrawIdx);
    if(vb>slot.vertex_capacity) {
        slot.vertex_capacity=vb+65536;
        slot.vertices=device_->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_VertexBuffer)
            .setSize(slot.vertex_capacity).setAutomaticBarriers(true));
    }
    if(ib>slot.index_capacity) {
        slot.index_capacity=ib+32768;
        slot.indices=device_->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_IndexBuffer)
            .setSize(slot.index_capacity).setAutomaticBarriers(true));
    }
    if(!slot.vertices||!slot.indices)return false;
    vertices_.resize(vb);indices_.resize(ib);std::size_t vo=0,io=0;
    for(const auto* list:data->CmdLists) {
        const auto vbytes=std::size_t(list->VtxBuffer.Size)*sizeof(ImDrawVert),ibytes=std::size_t(list->IdxBuffer.Size)*sizeof(ImDrawIdx);
        std::memcpy(vertices_.data()+vo,list->VtxBuffer.Data,vbytes);std::memcpy(indices_.data()+io,list->IdxBuffer.Data,ibytes);vo+=vbytes;io+=ibytes;
    }
    cmd->beginTransferPass();cmd->updateBuffer(slot.vertices.Get(),0,vertices_.data(),vb);cmd->updateBuffer(slot.indices.Get(),0,indices_.data(),ib);cmd->endTransferPass();
    cmd->setState(slot.vertices.Get(),qhwi::BufferState_VertexInput);cmd->setState(slot.indices.Get(),qhwi::BufferState_IndexInput);
    return true;
}
void PerformanceOverlay::Render(qhwi::CommandList* cmd,std::size_t slotIndex) {
    const auto* data=ImGui::GetDrawData();if(!data||!data->TotalVtxCount||data->DisplaySize.x<=0||data->DisplaySize.y<=0)return;
    auto& slot=frames_[slotIndex];
    const float constants[]{2.f/data->DisplaySize.x,-2.f/data->DisplaySize.y,-1.f-data->DisplayPos.x*2.f/data->DisplaySize.x,1.f+data->DisplayPos.y*2.f/data->DisplaySize.y};
    const auto bind=[&] {
        cmd->bindGraphicsPipeline(pipeline_.Get());cmd->bindGraphicsDescriptorSet(descriptor_.Get());cmd->pushGraphicsConstants(layout_.Get(),constants);
        cmd->bindVertexBuffer(slot.vertices.Get(),0,0,sizeof(ImDrawVert));cmd->bindIndexBuffer(slot.indices.Get(),sizeof(ImDrawIdx)==2?qhwi::IndexFormat::eUint16:qhwi::IndexFormat::eUint32);
        cmd->setViewport({.w=data->DisplaySize.x*data->FramebufferScale.x,.h=data->DisplaySize.y*data->FramebufferScale.y});
    };
    bind();int vertexOffset=0,indexOffset=0;
    for(const auto* list:data->CmdLists) {
        for(const auto& draw:list->CmdBuffer) {
            if(draw.UserCallback) { if(draw.UserCallback==ImDrawCallback_ResetRenderState)bind();else draw.UserCallback(list,&draw);continue; }
            const float left=std::max(0.f,(draw.ClipRect.x-data->DisplayPos.x)*data->FramebufferScale.x);
            const float top=std::max(0.f,(draw.ClipRect.y-data->DisplayPos.y)*data->FramebufferScale.y);
            const float right=std::min(data->DisplaySize.x*data->FramebufferScale.x,(draw.ClipRect.z-data->DisplayPos.x)*data->FramebufferScale.x);
            const float bottom=std::min(data->DisplaySize.y*data->FramebufferScale.y,(draw.ClipRect.w-data->DisplayPos.y)*data->FramebufferScale.y);
            if(right<=left||bottom<=top)continue;
            cmd->setScissor({.x=static_cast<unsigned>(left),.y=static_cast<unsigned>(top),.w=static_cast<unsigned>(right-left),.h=static_cast<unsigned>(bottom-top)});
            cmd->drawIndexed(draw.ElemCount,1,indexOffset+draw.IdxOffset,vertexOffset+draw.VtxOffset);
        }
        indexOffset+=list->IdxBuffer.Size;vertexOffset+=list->VtxBuffer.Size;
    }
}
void PerformanceOverlay::DrawFogBounds(const FogControls& fog,const std::array<float,16>& camera) {
    if(!fog.show_bounds||!fog.count)return;
    const auto& box=fog.boxes[fog.selected];
    std::array<ImVec2,8> projected;std::array<bool,8> visible{};
    const auto size=ImGui::GetIO().DisplaySize;
    for(unsigned i=0;i<8;++i) {
        std::array<float,3> relative{};
        for(unsigned a=0;a<3;++a)relative[a]=box.position[a]+((i&(1<<a))?.5f:-.5f)*box.size[a]-camera[a];
        const auto dot=[&](unsigned offset){return relative[0]*camera[offset]+relative[1]*camera[offset+1]+relative[2]*camera[offset+2];};
        const float z=dot(12);visible[i]=z>camera[7];
        if(visible[i])projected[i]={(.5f+.5f*dot(4)/(.75f*camera[3]*z))*size.x,(.5f-.5f*dot(8)/(.75f*z))*size.y};
    }
    auto* draw=ImGui::GetBackgroundDrawList();
    for(unsigned i=0;i<8;++i)for(unsigned axis=0;axis<3;++axis) {
        const unsigned j=i^(1<<axis);
        if(i<j&&visible[i]&&visible[j])draw->AddLine(projected[i],projected[j],IM_COL32(255,180,30,255),2);
    }
}
bool PerformanceOverlay::HandleMessage(HWND window,UINT message,WPARAM wParam,LPARAM lParam,bool mouseLook) {
    if(!ImGui::GetCurrentContext())return false;
    ImGui_ImplWin32_WndProcHandler(window,message,wParam,lParam);
    return !mouseLook && ImGui::GetIO().WantCaptureMouse &&
        (message==WM_LBUTTONDOWN||message==WM_LBUTTONUP||message==WM_RBUTTONDOWN||message==WM_RBUTTONUP||message==WM_MOUSEWHEEL);
}
bool PerformanceOverlay::WantsKeyboard() {return ImGui::GetCurrentContext()&&ImGui::GetIO().WantCaptureKeyboard;}
}
