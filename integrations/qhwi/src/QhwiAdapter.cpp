#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi_d3d12.h>
#include "ImageDecode.hpp"
#include "DirectionalLighting.hpp"
#include "ShadowAtlasCache.hpp"
#include "FrustumCulling.hpp"
#include "MeshLod.hpp"
#include "GpuVisibility.hpp"
#include "DrawPreparation.hpp"
#include "GraphicsBindings.hpp"
#include "BorrowedCommands.hpp"
#include "FrameResourceDevice.hpp"
#include "Win32CameraInput.hpp"
#include "SceneSettings.hpp"
#include "RayTracing.hpp"
#include "TreeWind.hpp"
#ifdef ART_VIEWER_UI
#include "PerformanceOverlay.hpp"
#endif
#ifdef ART_VIEWER_TRACY
#include <tracy/Tracy.hpp>
#include <qhwi/qhwi_profiling.h>
#endif
#include <iostream>
#include <map>
#include <limits>
#include <cwchar>
#include <cstdio>
#include <memory>
#include <array>
#include <bit>
#include <cstring>
#include <fstream>
#include <vector>
#include <cstdlib>
#include <span>
#include <cmath>
#include <chrono>
#include <windows.h>

namespace art::qhwi_adapter {

namespace {
bool EnvironmentEnabled(const char* name) {
    const auto* value=std::getenv(name);
    return value&&value[0]&&std::strcmp(value,"0")!=0;
}
LRESULT CALLBACK ViewerWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* input = reinterpret_cast<Win32CameraInput*>(GetWindowLongPtrW(window, GWLP_USERDATA));
#ifdef ART_VIEWER_UI
    if(PerformanceOverlay::HandleMessage(window,message,wParam,lParam,input&&input->IsLooking())) return 0;
#endif
    if (input && input->Handle(window,message,wParam,lParam)) return 0;
    if (message == WM_DPICHANGED) {
        const auto* suggested=reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window,nullptr,suggested->left,suggested->top,suggested->right-suggested->left,
            suggested->bottom-suggested->top,SWP_NOZORDER|SWP_NOACTIVATE);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}

const char* BackendName() noexcept {
    return "qhwi";
}

bool RunDeviceProbe() noexcept {
    qhwi::Context::Description description;
    description.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12);
    qhwi::D3dContext::Description d3dDescription(description);
    qhwi::D3dContext context(d3dDescription);
    if (context.init() != qhwi::ResultCode::eSuccess) {
        return false;
    }
    qhwi::D3dContext::EnumerateDeviceResults devices;
    context.enumerateDevices({}, devices);
    return devices.numResults > 0;
}

bool RunGeometry(std::span<const float> positions,
                 std::span<const std::uint32_t> indices, bool lit, bool fly = false, std::span<const PbrDraw> pbrDraws = {}, std::span<const PbrFramePass> framePasses = {},std::span<const PbrInstance> instances={},std::span<const PbrLocalLight> localLights={},PbrClusterGrid clusters={},const PbrGraphRecorder& graph={},const PbrResourceFactory& resourceFactory={},const PbrEnvironment& environment={},const PbrShadowPlanner& shadowPlanner={},const PbrLtcTables& ltc={}) noexcept {
    const bool hasEnvironment=!environment.specular.empty();
    auto validImage=[](const PbrEnvironmentImage& image){
        if(!image.width||!image.height||image.width>8192||image.height>4096||image.pixels.size()!=std::size_t(image.width)*image.height*4)return false;
        for(float v:image.pixels)if(!std::isfinite(v)||v<0||v>1e12f)return false;
        return true;
    };
    if(hasEnvironment) {
        if(!validImage(environment.diffuse)||!validImage(environment.brdf)||environment.specular.size()>14)return false;
        for(std::size_t i=0;i<environment.specular.size();++i) {
            const auto& level=environment.specular[i];
            if(!validImage(level)||level.width!=std::max(1u,environment.specular[0].width>>i)||level.height!=std::max(1u,environment.specular[0].height>>i))return false;
        }
    }
    const bool clusterAvailable=!framePasses.empty()&&framePasses.front()==PbrFramePass::ClusterAssignment;
    const bool depthPrepassActive=std::find(framePasses.begin(),framePasses.end(),PbrFramePass::DepthPrepass)!=framePasses.end();
    const auto clusterCells=std::uint64_t(clusters.columns)*clusters.rows*clusters.slices;
    const auto clusterBytes=clusterCells*(std::uint64_t(clusters.capacity)+1)*sizeof(std::uint32_t);
    if(!clusters.columns||clusters.columns>128||!clusters.rows||clusters.rows>128||!clusters.slices||clusters.slices>64||
       !clusters.capacity||clusters.capacity>64||clusterBytes>64ull*1024*1024)return false;
    if(localLights.size()>64)return false;
    bool hasRectangles=false;
    for(const auto& light:localLights) {
        const auto& v=light.values;
        for(float f:v)if(!std::isfinite(f))return false;
        if(v[15]==2){
            hasRectangles=true;float u2=0,v2=0,uv=0;for(unsigned d=0;d<3;++d){u2+=v[8+d]*v[8+d];v2+=v[12+d]*v[12+d];uv+=v[8+d]*v[12+d];}
            if(v[3]<=std::sqrt(u2+v2)||v[7]<0||v[4]<0||v[5]<0||v[6]<0||u2<=0||v2<=0||!std::isfinite(u2+v2)||std::abs(uv)>1e-4f*(std::sqrt(u2)*std::sqrt(v2)))return false;
            continue;
        }
        if(v[15]!=0)return false;
        if(v[3]<=0||v[3]*v[3]<=0||!std::isfinite(v[3]*v[3])||v[7]<0||v[14]<=0||
           v[4]<0||v[5]<0||v[6]<0||(v[13]!=0&&v[13]!=1))return false;
        if(v[13]==1) {
            const float length=v[8]*v[8]+v[9]*v[9]+v[10]*v[10];
            if(std::abs(length-1)>0.001f||v[11]<0||v[12]>1||v[12]<=v[11])return false;
        }
    }
    if(hasRectangles){if(ltc.matrix.size()!=64*64*4||ltc.amplitude.size()!=64*64*4)return false;
        for(float f:ltc.matrix)if(!std::isfinite(f))return false;for(float f:ltc.amplitude)if(!std::isfinite(f))return false;}
    const bool pbr = !pbrDraws.empty();
    const std::size_t floatsPerVertex = pbr ? (instances.empty()?21:12) : fly ? 10 : lit ? 6 : 3;
    if (positions.empty() || positions.size() % floatsPerVertex != 0 || indices.empty()) return false;
    const std::uint32_t gpuStride = static_cast<std::uint32_t>(sizeof(float) * floatsPerVertex);
    qhwi::Context::Description contextDescription;
    contextDescription.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12);
#ifndef NDEBUG
    contextDescription.setDebug(true);
#else
    contextDescription.setDebug(EnvironmentEnabled("ART_GPU_DEBUG"));
#endif
#ifdef ART_VIEWER_TRACY
    ZoneScopedN("QHWI viewer lifetime");
    tracy::SetThreadName("artEngine viewer");
#endif
    auto context = qhwi::createContext(contextDescription);
    if (!context) return false;

    struct DpiScope {
        DPI_AWARENESS_CONTEXT previous=SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        ~DpiScope() { if(previous) SetThreadDpiAwarenessContext(previous); }
    } dpiScope;
    Win32CameraInput cameraInput(fly);
    FlyCameraSettings cameraSettings;
    if(const auto* speed=std::getenv("ART_VIEWER_MOVE_SPEED");speed&&speed[0]) {
        const float value=std::strtof(speed,nullptr);
        if(!std::isfinite(value)||value<=0)return false;
        cameraSettings.base_speed=value;
    }
    FlyCamera camera(cameraSettings);
    if(const auto* pose=std::getenv("ART_VIEWER_CAMERA");pose&&pose[0]) {
        float x,y,z,yaw,pitch;
        if(std::sscanf(pose,"%f,%f,%f,%f,%f",&x,&y,&z,&yaw,&pitch)!=5||
           !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(yaw)||!std::isfinite(pitch))return false;
        camera.SetPose({x,y,z},yaw*0.01745329252f,pitch*0.01745329252f);
    }
    const wchar_t* className = L"artEngineQhwiViewer";
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = ViewerWindowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = className;
    RegisterClassW(&windowClass);
    const auto* widthText=std::getenv("ART_VIEWER_WIDTH");
    const auto* heightText=std::getenv("ART_VIEWER_HEIGHT");
    UINT initialWidth=widthText ? std::clamp(std::strtoul(widthText,nullptr,10),320UL,7680UL) : 1600;
    UINT initialHeight=heightText ? std::clamp(std::strtoul(heightText,nullptr,10),240UL,4320UL) : 900;
    RECT requested{0,0,static_cast<LONG>(initialWidth),static_cast<LONG>(initialHeight)};
    const DWORD windowStyle=EnvironmentEnabled("ART_VIEWER_LOCK_VIEWPORT")
        ? (WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX) : WS_OVERLAPPEDWINDOW;
    AdjustWindowRectExForDpi(&requested,windowStyle,FALSE,0,GetDpiForSystem());
    HWND window = CreateWindowExW(0, className, L"artEngine | QHWI PBR viewer",
        windowStyle | WS_VISIBLE, 40, 40, requested.right-requested.left, requested.bottom-requested.top,
        nullptr, nullptr, windowClass.hInstance, &cameraInput);
    if (!window) return false;
    if (!widthText && !heightText) ShowWindow(window,SW_MAXIMIZE);
    RECT client{}; GetClientRect(window,&client);
    initialWidth=static_cast<UINT>(client.right); initialHeight=static_cast<UINT>(client.bottom);
    if (!cameraInput.Register(window)) {
        std::cerr << "Raw mouse registration failed\n";
        DestroyWindow(window); return false;
    }
    if (fly) SetWindowTextW(window, L"artEngine | RMB look | WASD fly | Q/E height | Shift boost | Ctrl precision | Wheel speed | R reset");

    auto device = context->createDevice({});
    if (!device) return false;
    device->setWindowSurface(qhwi::ext::toWindowSurface(window, initialWidth, initialHeight));
    auto queue = device->createCommandQueue();
    if (!queue) return false;

    auto readShader = [](const char* name) {
        std::ifstream input(std::string(ART_QHWI_SHADER_DIR) + "/" + name, std::ios::binary | std::ios::ate);
        std::vector<std::byte> bytes;
        if (!input) return bytes;
        const auto size = input.tellg();
        bytes.resize(static_cast<std::size_t>(size));
        input.seekg(0);
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        return bytes;
    };
    const auto vertexDxil = readShader(pbr ? "pbr_vs.dxil" : fly ? "material_vs.dxil" : lit ? "scene_vs.dxil" : "triangle_vs.dxil");
    const auto pixelDxil = readShader(pbr ? "pbr_ps.dxil" : fly ? "material_ps.dxil" : lit ? "scene_ps.dxil" : "triangle_ps.dxil");
    if (vertexDxil.empty() || pixelDxil.empty()) return false;
    auto vertexShader = device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"), vertexDxil.data(), vertexDxil.size());
    auto pixelShader = device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"), pixelDxil.data(), pixelDxil.size());
    const bool hideOverlay=EnvironmentEnabled("ART_VIEWER_HIDE_UI");
    LightingControls lighting;
    lighting.cascades=bool(shadowPlanner);
    if(const char* v=std::getenv("ART_SHADOW_CACHE"))lighting.shadow_cache=std::strcmp(v,"0")!=0;
    if(const char* v=std::getenv("ART_SHADOW_CULLING"))lighting.caster_culling=std::strcmp(v,"0")!=0;
    lighting.cascade_debug=EnvironmentEnabled("ART_CASCADE_DEBUG");
    lighting.ibl=hasEnvironment;
    if(const char* setting=std::getenv("ART_IBL"))lighting.ibl=hasEnvironment&&std::strcmp(setting,"0")!=0;
    auto setting=[](const char* name,float fallback,float lo,float hi){const char* v=std::getenv(name);if(!v)return fallback;char* end=nullptr;float f=std::strtof(v,&end);return end!=v&&*end==0&&std::isfinite(f)?std::clamp(f,lo,hi):fallback;};
    lighting.environment_rotation=setting("ART_ENVIRONMENT_ROTATION",0,-180,180);
    lighting.environment_exposure=setting("ART_ENVIRONMENT_EXPOSURE",0,-10,10);
    lighting.intensity=setting("ART_SUN_INTENSITY",lighting.intensity,0,10);
    lighting.ambient=setting("ART_AMBIENT",lighting.ambient,0,.4f);
    lighting.shadow_distance=setting("ART_SHADOW_DISTANCE",1.5f,.02f,20);
    lighting.split_lambda=setting("ART_CASCADE_LAMBDA",.8f,0,1);
    lighting.cascade_blend=setting("ART_CASCADE_BLEND",.1f,0,.3f);
    const unsigned shadowSize=shadowPlanner?4096:2048;
    lighting.azimuth=setting("ART_SUN_AZIMUTH",lighting.azimuth,-180,180);
    lighting.elevation=setting("ART_SUN_ELEVATION",lighting.elevation,5,90);
    lighting.local_count=localLights.size();lighting.area_count=0;
    for(const auto& light:localLights)lighting.area_count+=light.values[15]==2;

    lighting.cluster_available=clusterAvailable;lighting.clustered=clusterAvailable;
    if(const auto* setting=std::getenv("ART_CLUSTERED_LIGHTING"))lighting.clustered=clusterAvailable&&std::strcmp(setting,"0")!=0;
    if(const auto* enabled=std::getenv("ART_LOCAL_LIGHTS"))lighting.local_areas=lighting.local_points=lighting.local_spots=std::strcmp(enabled,"0")!=0;
    if(const char* v=std::getenv("ART_AREA_LIGHTS"))lighting.local_areas=lighting.local_areas&&std::strcmp(v,"0")!=0;
    if(const auto* enabled=std::getenv("ART_SHADOWS"))lighting.shadows=std::strcmp(enabled,"0")!=0;
    const auto requiredShadowSupport=qhwi::FormatSupport_DepthStencilAttachment|qhwi::FormatSupport_SampledImage;
    const bool shadowSupported=(device->queryFormatSupport(qhwi::Format::eD32Float)&requiredShadowSupport)==requiredShadowSupport;
    if(pbr && !shadowSupported) {std::cerr<<"Sampled D32 directional shadows unsupported\n";return false;}
    auto shadowTexture=pbr?device->createTexture(qhwi::TextureDesc().setName("directional_shadow_depth")
        .setWidth(shadowSize).setHeight(shadowSize).setFormat(qhwi::Format::eD32Float)
        .setUsage(qhwi::TextureUsage_DepthStencilAttachment|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true)):nullptr;
    if(pbr&&!shadowTexture)return false;
    LightVector sceneMinimum{positions[0],positions[1],positions[2]},sceneMaximum=sceneMinimum;
    for(std::size_t v=0;v<positions.size();v+=floatsPerVertex)for(unsigned axis=0;axis<3;++axis) {
        sceneMinimum[axis]=std::min(sceneMinimum[axis],positions[v+axis]);
        sceneMaximum[axis]=std::max(sceneMaximum[axis],positions[v+axis]);
    }
    std::vector<PbrDraw> authoredDraws(pbrDraws.begin(),pbrDraws.end());
    if(const auto* enabled=std::getenv("ART_THIN_LIGHTING");enabled&&std::strcmp(enabled,"0")==0)
        for(auto& draw:authoredDraws)draw.thin_surface[3]=0;
    pbrDraws=authoredDraws;
    const PbrInstance identityInstance;
    std::vector<PbrInstance> instanceStorage;
    std::vector<PbrDraw> standaloneDraws;
    if(pbr&&instances.empty()){
        standaloneDraws.assign(pbrDraws.begin(),pbrDraws.end());
        for(std::size_t i=0;i<standaloneDraws.size();++i){standaloneDraws[i].first_instance=std::uint32_t(i);standaloneDraws[i].instance_count=1;}
        pbrDraws=standaloneDraws;
    }
    if(instances.empty())instanceStorage.assign(pbr?standaloneDraws.size():1,identityInstance);
    else instanceStorage.assign(instances.begin(),instances.end());
    auto instanceData=std::span<PbrInstance>(instanceStorage);
    const bool cascadeSelfTest=EnvironmentEnabled("ART_CASCADE_SELF_TEST")&&bool(shadowPlanner);
    auto instanceBuffer=pbr?device->createBuffer(qhwi::BufferDesc().setName("scene_instances")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_StructuredBuffer)
        .setSize(instanceData.size_bytes()).setAutomaticBarriers(true)):nullptr;
    if(pbr&&!instanceBuffer)return false;
    std::vector<std::uint8_t> instanceActive(instanceData.size(),1);
    std::vector<PbrLocalLight> lightStorage(localLights.begin(),localLights.end());
    if(lightStorage.empty())lightStorage.resize(1);
    if(hasRectangles){lightStorage.resize(64+4096);
        for(unsigned i=0;i<4096;++i){auto& values=lightStorage[64+i].values;std::copy_n(ltc.matrix.begin()+i*4,4,values.begin());std::copy_n(ltc.amplitude.begin()+i*4,4,values.begin()+4);}}
    const std::span<const PbrLocalLight> uploadLights=lightStorage;
    if(hasRectangles)std::cout<<"LTC lookup: 4096 records in shared local-light SRV; total buffer bytes="<<uploadLights.size_bytes()<<"\n";
    auto localLightBuffer=pbr?device->createBuffer(qhwi::BufferDesc().setName("local_lights")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_StructuredBuffer)
        .setSize(uploadLights.size_bytes()).setAutomaticBarriers(true)):nullptr;
    if(pbr&&!localLightBuffer)return false;
    LightingMemorySession memorySession(*device.Get());
    if(pbr) {
        auto initialized=memorySession.Initialize(resourceFactory);
        if(!initialized){std::cerr<<"Lighting memory initialization failed: "<<initialized.GetError().message<<"\n";DestroyWindow(window);return false;}
    }
    // One writable list per in-flight frame; reuse follows that slot's fence.
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> clusterBuffers,localConstantBuffers;
    std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> clusterSets;
    qre::RefCountPtr<qhwi::PipelineLayout> clusterLayout;
    qre::RefCountPtr<qhwi::ComputePipeline> clusterPipeline;
    if(pbr) {
        if(memorySession.owner) {
            for(std::size_t slot=0;slot<clusterBuffers.size();++slot) {
                const auto b=memorySession.owner->Buffers(slot);
                clusterBuffers[slot]=memorySession.backend.Resolve(b.clusters,{clusterBytes,rhi::BufferUsage::Storage,rhi::MemoryType::DeviceLocal});
                localConstantBuffers[slot]=memorySession.backend.Resolve(b.constants,{256,rhi::BufferUsage::Uniform,rhi::MemoryType::Upload});
                if(!clusterBuffers[slot]||!localConstantBuffers[slot]||
                   (slot&&(clusterBuffers[slot].Get()==clusterBuffers[0].Get()||localConstantBuffers[slot].Get()==localConstantBuffers[0].Get()))) {
                    std::cerr<<"Lighting memory buffers do not match renderer configuration or overlap frame slots\n";
                    DestroyWindow(window);return false;
                }
            }
        } else {
        for(auto& buffer:clusterBuffers) {
            buffer=device->createBuffer(qhwi::BufferDesc().setName("cluster_light_lists")
                .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_StructuredBuffer|qhwi::BufferUsage_StorageBuffer)
                .setSize(clusterBytes).setAutomaticBarriers(true));
            if(!buffer)return false;
        }
        for(auto& buffer:localConstantBuffers) {
            buffer=device->createBuffer(qhwi::BufferDesc().setName("local_lighting_constants")
                .setHeapType(qhwi::HeapType::eUpload).setUsage(qhwi::BufferUsage_ConstantBuffer)
                .setSize(256).setAutomaticBarriers(true));
            if(!buffer)return false;
        }
        }
        auto bindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc()
            .addStructuredBuffer(8,qhwi::ShaderStage_Compute).addStorageBuffer(0,qhwi::ShaderStage_Compute).addConstantBuffer(3,qhwi::ShaderStage_Compute));
        if(!bindings)return false;
        qhwi::PipelineLayoutDesc description;
        description.addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=64});
        description.addDescriptorSetLayout(bindings.Get());
        clusterLayout=device->createPipelineLayout(description);
        const auto dxil=readShader("cluster_assignment.dxil");
        if(!clusterLayout||dxil.empty())return false;
        auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),dxil.data(),dxil.size());
        if(!shader)return false;
        clusterPipeline=device->createComputePipeline(qhwi::ComputePipelineDesc().setName("cluster_assignment")
            .setLayout(clusterLayout.Get()).setComputeShader(shader.Get()));
        if(!clusterPipeline)return false;
        for(std::size_t slot=0;slot<clusterSets.size();++slot) {
            qhwi::DescriptorSetDesc set;set.setLayout(bindings.Get());
            set.addStructuredBuffer(8,localLightBuffer.Get(),sizeof(PbrLocalLight));
            set.addStorageBuffer(0,clusterBuffers[slot].Get(),sizeof(std::uint32_t));
            set.addConstantBuffer(3,localConstantBuffers[slot].Get());
            clusterSets[slot]=device->createDescriptorSet(set);
            if(!clusterSets[slot])return false;
        }
    }
    std::size_t maximumVisibleIds=0;
    for(const auto& draw:pbrDraws)maximumVisibleIds+=draw.instance_count;
    if(maximumVisibleIds>std::numeric_limits<std::uint32_t>::max()/(shadowPlanner?4u:1u))return false;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> visibleIdBuffers;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> shadowIdentityIds;
    std::vector<std::uint32_t> identityIds(instanceData.size());
    for(std::size_t i=0;i<identityIds.size();++i)identityIds[i]=static_cast<std::uint32_t>(i);
    if(pbr) {
        for(auto& buffer:visibleIdBuffers) {
            buffer=device->createBuffer(qhwi::BufferDesc().setName("visible_instance_ids")
                .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_StructuredBuffer|qhwi::BufferUsage_RWStructuredBuffer)
                .setSize(maximumVisibleIds*sizeof(std::uint32_t)).setAutomaticBarriers(true));
            if(!buffer)return false;
        }
        for(auto& buffer:shadowIdentityIds) {buffer=device->createBuffer(qhwi::BufferDesc().setName("shadow_instance_identity_ids")
            .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_StructuredBuffer)
            .setSize(std::max(identityIds.size(),maximumVisibleIds*4)*sizeof(std::uint32_t)).setAutomaticBarriers(true));
        if(!buffer)return false;}
    }

    if(pbr&&!instances.empty()) {sceneMinimum={-0.5f,-0.5f,-0.5f};sceneMaximum={0.5f,0.5f,0.5f};}
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> sunConstantBuffers;
    if(pbr)for(auto& buffer:sunConstantBuffers) {
        buffer=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eUpload)
            .setUsage(qhwi::BufferUsage_ConstantBuffer).setSize(256).setAutomaticBarriers(true));
        if(!buffer)return false;
    }
    qre::RefCountPtr<qhwi::DescriptorSetLayout> materialLayout;
    qhwi::PipelineLayoutDesc layoutDescription;
    std::vector<std::array<float,12>> thinRecords;
    std::vector<unsigned> thinIndices;
    for(const auto& draw:pbrDraws){auto it=std::find(thinRecords.begin(),thinRecords.end(),draw.thin_surface);
        thinIndices.push_back(unsigned(it-thinRecords.begin()));if(it==thinRecords.end())thinRecords.push_back(draw.thin_surface);}
    qre::RefCountPtr<qhwi::Buffer> thinBuffer;
    if(pbr){thinBuffer=device->createBuffer(qhwi::BufferDesc().setName("authored_thin_materials").setHeapType(qhwi::HeapType::eUpload)
        .setUsage(qhwi::BufferUsage_StructuredBuffer).setSize(thinRecords.size()*48).setAutomaticBarriers(true));
        if(!thinBuffer)return false;auto* mapped=thinBuffer->map(0,thinRecords.size()*48);if(!mapped)return false;
        std::memcpy(mapped,thinRecords.data(),thinRecords.size()*48);thinBuffer->unmap();}
    if (fly) layoutDescription.addPushConstantRange({.shaderRegister=0, .registerSpace=0,
        .shaderStages=static_cast<qhwi::ShaderStageMask>(pbr ? (qhwi::ShaderStage_Vertex|qhwi::ShaderStage_Pixel) : qhwi::ShaderStage_Vertex), .offset=0, .size=64});
    if(pbr)layoutDescription.addPushConstantRange({.shaderRegister=2,.shaderStages=qhwi::ShaderStage_Vertex|qhwi::ShaderStage_Pixel,.size=48});
    if (pbr) {
        qhwi::DescriptorSetLayoutDesc description;
        for (unsigned slot=0; slot<6; ++slot) description.addTexture(slot, qhwi::ShaderStage_Pixel);
        // Shadow settings live in b3, leaving root-signature space for AO t13.
        for(unsigned slot=10;slot<15;++slot)description.addTexture(slot,qhwi::ShaderStage_Pixel);
        description.addStructuredBuffer(15,qhwi::ShaderStage_Pixel).addTexture(16,qhwi::ShaderStage_Pixel).addTexture(17,qhwi::ShaderStage_Pixel);
        description.addSampler(0, qhwi::ShaderStage_Pixel);
        description.addStructuredBuffer(6,qhwi::ShaderStage_Vertex).addStructuredBuffer(7,qhwi::ShaderStage_Vertex).addStructuredBuffer(8,qhwi::ShaderStage_Pixel).addStructuredBuffer(9,qhwi::ShaderStage_Pixel).addConstantBuffer(3,qhwi::ShaderStage_Pixel);
        description.addConstantBuffer(1,qhwi::ShaderStage_Vertex|qhwi::ShaderStage_Pixel);
        materialLayout = device->createDescriptorSetLayout(description);
        if (!materialLayout) return false;
        layoutDescription.addDescriptorSetLayout(materialLayout.Get());
    }
    auto layout = device->createPipelineLayout(layoutDescription);
    qhwi::VertexInputState inputState;
    inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "POSITION", .semanticIndex = 0, .binding = 0,
        .format = qhwi::Format::eRgb32Float, .offset = 0, .stride = gpuStride});
    if (lit) inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "NORMAL", .semanticIndex = 0, .binding = 0,
        .format = qhwi::Format::eRgb32Float, .offset = sizeof(float) * 3, .stride = gpuStride});
    if (fly) inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "COLOR", .semanticIndex = 0, .binding = 0,
        .format = qhwi::Format::eRgba32Float, .offset = sizeof(float) * 6, .stride = gpuStride});
    if (pbr) {
        inputState.vertexInputAttributeDescriptions.push_back({.semanticName="TEXCOORD", .semanticIndex=1, .binding=0, .format=qhwi::Format::eRg32Float, .offset=sizeof(float)*10, .stride=gpuStride});
    }
    auto pipelineDescription = qhwi::GraphicsPipelineDesc()
        .setLayout(layout).setVertexShader(vertexShader).setPixelShader(pixelShader)
        .setVertexInputState(inputState).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
        .setRasterizerState({.cullMode = qhwi::CullMode::eNone,.frontFaceCounterClockwise=pbr})
        .setDepthStencilState({.enableDepthTest = true, .enableDepthWrite = !pbr||!depthPrepassActive,.depthCompareOp=qhwi::CompareOp::eLessEqual})
        // QHWI's D3D12 swapchain currently exposes UNORM render targets.
        .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm})
        .setDepthStencilFormat(qhwi::Format::eD32Float);
    auto pipeline = device->createGraphicsPipeline(pipelineDescription);
    qre::RefCountPtr<qhwi::GraphicsPipeline> blendedPipeline, culledPipeline, culledBlendedPipeline;
    if (pbr) {
        qhwi::BlendState blend;
        blend.colorAttachmentBlendStates.push_back({.enableBlend=true,
            .srcColorBlendFactor=qhwi::BlendFactor::eSrcAlpha, .dstColorBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha,
            .colorBlendOp=qhwi::BlendOp::eAdd, .srcAlphaBlendFactor=qhwi::BlendFactor::eOne,
            .dstAlphaBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha});
        pipelineDescription.setBlendState(blend).setDepthStencilState({.enableDepthTest=true,.enableDepthWrite=false,.depthCompareOp=qhwi::CompareOp::eLessEqual});
        blendedPipeline = device->createGraphicsPipeline(pipelineDescription);
        if (!blendedPipeline) return false;
        // glTF front faces are counter-clockwise. The view uses a reflected Z
        // axis; the projection's viewport convention restores screen winding.
        pipelineDescription.setRasterizerState({.cullMode=qhwi::CullMode::eBack,.frontFaceCounterClockwise=true});
        culledBlendedPipeline=device->createGraphicsPipeline(pipelineDescription);
        pipelineDescription.setBlendState({}).setDepthStencilState({.enableDepthTest=true,.enableDepthWrite=!depthPrepassActive,.depthCompareOp=qhwi::CompareOp::eLessEqual});
        culledPipeline=device->createGraphicsPipeline(pipelineDescription);
        if (!culledPipeline || !culledBlendedPipeline) return false;
    }
    if (!vertexShader || !pixelShader || !layout || !pipeline) return false;
    qre::RefCountPtr<qhwi::GraphicsPipeline> shadowPipeline,shadowCulledPipeline;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> shadowMaterialLayout;
    qre::RefCountPtr<qhwi::PipelineLayout> shadowLayout;
    if(pbr) {
        const auto vs=readShader("shadow_vs.dxil"),ps=readShader("shadow_ps.dxil");
        if(vs.empty()||ps.empty())return false;
        auto shadowVS=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"),vs.data(),vs.size());
        auto shadowPS=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"),ps.data(),ps.size());
        shadowMaterialLayout=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc()
            .addTexture(0,qhwi::ShaderStage_Pixel).addSampler(0,qhwi::ShaderStage_Pixel)
            .addStructuredBuffer(6,qhwi::ShaderStage_Vertex).addStructuredBuffer(7,qhwi::ShaderStage_Vertex));
        if(!shadowMaterialLayout)return false;
        shadowLayout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(shadowMaterialLayout.Get())
            .addPushConstantRange({.shaderRegister=1,.shaderStages=qhwi::ShaderStage_Vertex|qhwi::ShaderStage_Pixel,.size=80})
            .addPushConstantRange({.shaderRegister=2,.shaderStages=qhwi::ShaderStage_Vertex|qhwi::ShaderStage_Pixel,.size=48}));
        if(!shadowLayout)return false;
        auto desc=qhwi::GraphicsPipelineDesc().setLayout(shadowLayout).setVertexShader(shadowVS).setPixelShader(shadowPS)
            .setVertexInputState(inputState).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
            .setRasterizerState({.cullMode=qhwi::CullMode::eNone,.frontFaceCounterClockwise=true,.depthBias=100})
            .setDepthStencilState({.enableDepthTest=true,.enableDepthWrite=true})
            .setDepthStencilFormat(qhwi::Format::eD32Float);
        shadowPipeline=device->createGraphicsPipeline(desc);
        desc.setRasterizerState({.cullMode=qhwi::CullMode::eBack,.frontFaceCounterClockwise=true,.depthBias=100});
        shadowCulledPipeline=device->createGraphicsPipeline(desc);
        if(!shadowPipeline||!shadowCulledPipeline)return false;
    }
    // Share the scene shader interface for the hardware depth prepass.
    qre::RefCountPtr<qhwi::PipelineLayout> depthLayout;
    qre::RefCountPtr<qhwi::GraphicsPipeline> depthPipeline,depthCulledPipeline;
    if(pbr) {
        depthLayout=layout;
        // Preserve the working scene shader interface and alpha clipping.
        // Masking color writes makes this pass contribute only hardware depth.
        qhwi::BlendState depthBlend;
        depthBlend.colorAttachmentBlendStates.push_back({.colorWriteMask=1});
        auto desc=qhwi::GraphicsPipelineDesc().setLayout(depthLayout).setVertexShader(vertexShader).setPixelShader(pixelShader)
            .setVertexInputState(inputState).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
            .setRasterizerState({.cullMode=qhwi::CullMode::eNone,.frontFaceCounterClockwise=true})
            .setDepthStencilState({.enableDepthTest=true,.enableDepthWrite=true})
            .setBlendState(depthBlend).setColorAttachmentFormats({qhwi::Format::eR32Float}).setDepthStencilFormat(qhwi::Format::eD32Float);
        depthPipeline=device->createGraphicsPipeline(desc);
        desc.setRasterizerState({.cullMode=qhwi::CullMode::eBack,.frontFaceCounterClockwise=true});
        depthCulledPipeline=device->createGraphicsPipeline(desc);
        if(!depthPipeline||!depthCulledPipeline)return false;
    }
    auto vertexBuffer = device->createBuffer(qhwi::BufferDesc().setName("gltf_positions")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_VertexBuffer|qhwi::BufferUsage_ByteAddressBuffer|qhwi::BufferUsage_StorageBuffer|qhwi::BufferUsage_AccelerationStructureBuildSource).setSize(positions.size() / floatsPerVertex * gpuStride).setAutomaticBarriers(true));
    const bool lodEnabled=pbr&&setting("ART_MESH_LOD",1,0,1)>0;
    const float lodPixels=setting("ART_LOD_PIXELS",1.f,.1f,8.f);
    std::vector<unsigned> lodIndices;
    const auto lodChains=BuildMeshLods(positions,unsigned(floatsPerVertex),indices,pbrDraws,lodIndices,lodEnabled);
    std::vector<MeshLodRange> selectedLods(pbrDraws.size());
    std::uint64_t lodSavedTriangles=0,lodFrames=0;
    std::cout<<"Mesh LOD: enabled="<<lodEnabled<<", original indices="<<indices.size()<<", appended="<<lodIndices.size()-indices.size()<<"\n";
    auto indexBuffer = device->createBuffer(qhwi::BufferDesc().setName("gltf_indices")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_IndexBuffer|qhwi::BufferUsage_StructuredBuffer|qhwi::BufferUsage_AccelerationStructureBuildSource).setSize(lodIndices.size()*sizeof(unsigned)).setAutomaticBarriers(true));
    if (!vertexBuffer || !indexBuffer) return false;
    auto createDepthTexture = [&](UINT width, UINT height) {
        return device->createTexture(qhwi::TextureDesc()
            .setName("gltf_preview_depth").setWidth(width).setHeight(height)
            .setFormat(qhwi::Format::eD32Float)
            .setUsage(qhwi::TextureUsage_DepthStencilAttachment)
            .setAutomaticBarriers(true));
    };
    auto depthTexture = createDepthTexture(initialWidth, initialHeight);
    if (!depthTexture) return false;
    const auto createLinearDepth=[&](UINT width,UINT height) {
        return device->createTexture(qhwi::TextureDesc().setName("scene_linear_depth")
            .setWidth(width).setHeight(height).setFormat(qhwi::Format::eR32Float)
            .setUsage(qhwi::TextureUsage_ColorAttachment|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
    };
    auto linearDepth=pbr?createLinearDepth(initialWidth,initialHeight):qre::RefCountPtr<qhwi::Texture>{};
    if(pbr&&!linearDepth)return false;
    auto createAo=[&](UINT width,UINT height) {
        return device->createTexture(qhwi::TextureDesc().setName("ambient_occlusion")
            .setWidth(width).setHeight(height).setFormat(qhwi::Format::eR32Float)
            .setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
    };
    auto aoTexture=pbr?createAo(initialWidth,initialHeight):qre::RefCountPtr<qhwi::Texture>{};
    auto createRayOutput=[&](UINT width,UINT height) {return device->createTexture(qhwi::TextureDesc().setName("ray_lighting")
        .setWidth(width).setHeight(height).setFormat(qhwi::Format::eRgba16Float)
        .setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));};
    auto rayOutput=pbr?createRayOutput(initialWidth,initialHeight):qre::RefCountPtr<qhwi::Texture>{};
    qre::RefCountPtr<qhwi::DescriptorSetLayout> rayClearBindings;
    qre::RefCountPtr<qhwi::PipelineLayout> rayClearLayout;
    qre::RefCountPtr<qhwi::ComputePipeline> rayClearPipeline;
    qre::RefCountPtr<qhwi::DescriptorSet> rayClearSet;
    std::unique_ptr<RayTracingScene> rayScene;
    bool rayAttempted=false;std::uint64_t rayRevision=0;
    const auto rebuildRayClear=[&](){rayClearSet=device->createDescriptorSet(qhwi::DescriptorSetDesc(rayClearBindings.Get()).addStorageImage(0,rayOutput.Get()));return bool(rayClearSet);};
    if(pbr) {
        if(!rayOutput)return false;
        rayClearBindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addStorageImage(0,qhwi::ShaderStage_Compute));
        rayClearLayout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(rayClearBindings.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=16}));
        const auto bytes=readShader("clear_ray_lighting.dxil");if(bytes.empty())return false;
        auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
        rayClearPipeline=device->createComputePipeline(qhwi::ComputePipelineDesc().setLayout(rayClearLayout.Get()).setComputeShader(shader.Get()));
        if(!rayClearPipeline||!rebuildRayClear())return false;
        lighting.ray.available=device->supportsRayQuery()&&depthPrepassActive&&!EnvironmentEnabled("ART_RT_FORCE_UNAVAILABLE");
        lighting.ray.status=lighting.ray.available?"Hardware ray queries available; enable a feature to build the scene":"Ray queries/depth unavailable; raster fallback";
        lighting.ray.shadows=EnvironmentEnabled("ART_RT_SHADOWS");lighting.ray.reflections=EnvironmentEnabled("ART_RT_REFLECTIONS");
        lighting.ray.volume_shadows=EnvironmentEnabled("ART_RT_VOLUME_SHADOWS");
        lighting.ray.reflection_samples=int(setting("ART_RT_REFLECTION_SAMPLES",2,1,8));
        lighting.ray.volume_stride=int(setting("ART_RT_VOLUME_STRIDE",2,1,16));
        lighting.ray.bias=setting("ART_RT_BIAS",.00001f,.000001f,.01f);lighting.ray.distance=setting("ART_RT_DISTANCE",2,.01f,20);
        lighting.ray.reflection_gain=setting("ART_RT_REFLECTION_GAIN",1,0,2);
        std::cout<<"Ray queries: "<<(lighting.ray.available?"available":"unavailable")<<"\n";
    }
    qre::RefCountPtr<qhwi::DescriptorSetLayout> aoBindings;
    qre::RefCountPtr<qhwi::PipelineLayout> aoLayout;
    qre::RefCountPtr<qhwi::ComputePipeline> aoPipeline;
    qre::RefCountPtr<qhwi::DescriptorSet> aoSet;
    const auto rebuildAoSet=[&]() {
        aoSet=device->createDescriptorSet(qhwi::DescriptorSetDesc(aoBindings.Get())
            .addTexture(0,linearDepth.Get()).addStorageImage(0,aoTexture.Get()));
        return bool(aoSet);
    };
    if(pbr) {
        if(!aoTexture)return false;
        aoBindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc()
            .addTexture(0,qhwi::ShaderStage_Compute).addStorageImage(0,qhwi::ShaderStage_Compute));
        aoLayout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(aoBindings.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=32}));
        const auto bytes=readShader("ssao.dxil");if(bytes.empty())return false;
        auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
        aoPipeline=device->createComputePipeline(qhwi::ComputePipelineDesc().setLayout(aoLayout.Get()).setComputeShader(shader.Get()));
        if(!aoPipeline||!rebuildAoSet())return false;
        lighting.sampled_depth_available=depthPrepassActive;
        if(const auto* mode=std::getenv("ART_AO")) {
            if(std::strcmp(mode,"ssao")==0)lighting.ambient_occlusion=AmbientOcclusionRequest::Ssao;
            else if(std::strcmp(mode,"gtao")==0){std::cerr<<"GTAO unavailable; falling back to Off\n";}
        }
        lighting.ao_debug=EnvironmentEnabled("ART_AO_DEBUG");
        lighting.ao_radius=setting("ART_AO_RADIUS",.03f,.0001f,.5f);
        lighting.ao_strength=setting("ART_AO_STRENGTH",1.f,0,4);
        lighting.ao_bias=setting("ART_AO_BIAS",.0002f,.00001f,.01f);
    }
    qre::RefCountPtr<qhwi::DescriptorSetLayout> fogBindings;
    qre::RefCountPtr<qhwi::PipelineLayout> fogLayout;
    qre::RefCountPtr<qhwi::GraphicsPipeline> fogPipeline;
    std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> fogSets;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> fogConstants;
    const auto rebuildFogSet=[&]() {
        for(unsigned slot=0;slot<2;++slot) {
            fogSets[slot]=device->createDescriptorSet(qhwi::DescriptorSetDesc(fogBindings.Get())
                .addTexture(0,linearDepth.Get()).addTexture(5,shadowTexture.Get()).addConstantBuffer(4,fogConstants[slot].Get()));
            if(!fogSets[slot])return false;
        }
        return true;
    };
    if(pbr) {
        for(auto& buffer:fogConstants) {
            buffer=device->createBuffer(qhwi::BufferDesc().setName("fog_constants").setHeapType(qhwi::HeapType::eUpload)
                .setUsage(qhwi::BufferUsage_ConstantBuffer).setSize(528).setAutomaticBarriers(true));
            if(!buffer)return false;
        }
        fogBindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addTexture(0,qhwi::ShaderStage_Pixel)
            .addTexture(5,qhwi::ShaderStage_Pixel).addConstantBuffer(4,qhwi::ShaderStage_Pixel));
        fogLayout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(fogBindings.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Pixel,.size=80}));
        static_assert(80<=qhwi::MaxPushConstantSize);
        lighting.fog.steps=int(setting("ART_FOG_STEPS",64,16,128));
        lighting.fog.ambient=setting("ART_FOG_AMBIENT",.08f,0,1);
        lighting.fog.sun_gain=setting("ART_FOG_SUN_GAIN",2,0,10);
        lighting.fog.anisotropy=setting("ART_FOG_ANISOTROPY",.3f,-.8f,.8f);
        lighting.fog.sun_shadows=!std::getenv("ART_FOG_SUN_SHADOWS")||EnvironmentEnabled("ART_FOG_SUN_SHADOWS");
        lighting.fog.shadow_softness=setting("ART_FOG_SHADOW_SOFTNESS",4,0,24);
        lighting.fog.debug_view=int(setting("ART_FOG_DEBUG",0,0,2));
        auto& sky=lighting.sky;
        sky.enabled=!std::getenv("ART_SKY")||EnvironmentEnabled("ART_SKY");
        sky.replace_imported=!std::getenv("ART_SKY_REPLACE_IMPORTED")||EnvironmentEnabled("ART_SKY_REPLACE_IMPORTED");
        sky.clouds=!std::getenv("ART_CLOUDS")||EnvironmentEnabled("ART_CLOUDS");
        sky.cloud_shadows=!std::getenv("ART_CLOUD_SHADOWS")||EnvironmentEnabled("ART_CLOUD_SHADOWS");
        sky.model=int(setting("ART_SKY_MODEL",0,0,1));sky.turbidity=setting("ART_SKY_TURBIDITY",2,1,6);
        sky.exposure=setting("ART_SKY_EXPOSURE",1,.1f,5);
        sky.rayleigh=setting("ART_SKY_RAYLEIGH",1,0,3);sky.mie=setting("ART_SKY_MIE",1,0,4);
        sky.coverage=setting("ART_CLOUD_COVERAGE",.55f,0,1);sky.density=setting("ART_CLOUD_DENSITY",3,0,10);
        sky.base_height=setting("ART_CLOUD_BASE",2000,100,12000);sky.thickness=setting("ART_CLOUD_THICKNESS",1000,100,6000);
        sky.scale=setting("ART_CLOUD_SCALE",.8f,.1f,3);sky.steps=int(setting("ART_CLOUD_STEPS",64,16,192));
        sky.wind_speed=setting("ART_CLOUD_WIND_SPEED",15,0,60);sky.wind_angle=setting("ART_CLOUD_WIND_ANGLE",0,-180,180);
        sky.observer_height=setting("ART_SKY_ALTITUDE",100,1,20000);sky.meters_per_unit=setting("ART_SKY_METERS_PER_UNIT",1000,1,100000);
        sky.fixed_time=setting("ART_SKY_TIME",-1,-1,86400);
        std::cout<<"Atmospheric sky: "<<(sky.enabled?"ON":"OFF")<<", tagged imported sky batches="
            <<std::count_if(pbrDraws.begin(),pbrDraws.end(),[](const auto& draw){return draw.sky_geometry;})<<"\n";
        const auto vs=readShader("fog_vs.dxil"),ps=readShader("fog_ps.dxil");
        if(!fogBindings||!fogLayout||vs.empty()||ps.empty())return false;
        const auto vertex=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"),vs.data(),vs.size());
        const auto pixel=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"),ps.data(),ps.size());
        qhwi::BlendState blend;
        blend.colorAttachmentBlendStates.push_back({.enableBlend=true,.srcColorBlendFactor=qhwi::BlendFactor::eOne,
            .dstColorBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha,.srcAlphaBlendFactor=qhwi::BlendFactor::eOne,
            .dstAlphaBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha});
        fogPipeline=device->createGraphicsPipeline(qhwi::GraphicsPipelineDesc().setLayout(fogLayout.Get())
            .setVertexShader(vertex.Get()).setPixelShader(pixel.Get()).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
            .setRasterizerState({.cullMode=qhwi::CullMode::eNone}).setBlendState(blend)
            .setDepthStencilState({.enableDepthTest=false,.enableDepthWrite=false})
            .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm}).setDepthStencilFormat(qhwi::Format::eD32Float));
        if(!fogPipeline||!rebuildFogSet())return false;
    }
    const bool halfFogEnabled=setting("ART_FOG_HALF_RES",1,0,1)>0;
    if(pbr)std::cout<<"Ray-traced fog resolution: "<<(halfFogEnabled?"half (depth-aware reconstruction)":"full")<<"\n";
    const auto createHalfFog=[&](UINT width,UINT height) {return device->createTexture(qhwi::TextureDesc().setName("half_resolution_fog")
        .setWidth((width+1)/2).setHeight((height+1)/2).setFormat(qhwi::Format::eRgba16Float)
        .setUsage(qhwi::TextureUsage_ColorAttachment|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));};
    auto halfFog=pbr?createHalfFog(initialWidth,initialHeight):qre::RefCountPtr<qhwi::Texture>{};
    qre::RefCountPtr<qhwi::DescriptorSetLayout> fogReconstructBindings;
    qre::RefCountPtr<qhwi::PipelineLayout> fogReconstructLayout;
    qre::RefCountPtr<qhwi::GraphicsPipeline> fogReconstructPipeline;
    qre::RefCountPtr<qhwi::DescriptorSet> fogReconstructSet;
    const auto rebuildFogReconstruct=[&]() {
        fogReconstructSet=device->createDescriptorSet(qhwi::DescriptorSetDesc(fogReconstructBindings.Get())
            .addTexture(0,halfFog.Get()).addTexture(1,linearDepth.Get()));
        return bool(fogReconstructSet);
    };
    if(pbr) {
        if(!halfFog)return false;
        fogReconstructBindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc()
            .addTexture(0,qhwi::ShaderStage_Pixel).addTexture(1,qhwi::ShaderStage_Pixel));
        fogReconstructLayout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(fogReconstructBindings.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Pixel,.size=16}));
        const auto vs=readShader("fog_reconstruct_vs.dxil"),ps=readShader("fog_reconstruct_ps.dxil");
        if(vs.empty()||ps.empty())return false;
        const auto vertex=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"),vs.data(),vs.size());
        const auto pixel=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"),ps.data(),ps.size());
        qhwi::BlendState blend;blend.colorAttachmentBlendStates.push_back({.enableBlend=true,.srcColorBlendFactor=qhwi::BlendFactor::eOne,
            .dstColorBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha,.srcAlphaBlendFactor=qhwi::BlendFactor::eOne,.dstAlphaBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha});
        fogReconstructPipeline=device->createGraphicsPipeline(qhwi::GraphicsPipelineDesc().setLayout(fogReconstructLayout.Get())
            .setVertexShader(vertex.Get()).setPixelShader(pixel.Get()).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
            .setRasterizerState({.cullMode=qhwi::CullMode::eNone}).setBlendState(blend)
            .setDepthStencilState({.enableDepthTest=false,.enableDepthWrite=false})
            .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm}).setDepthStencilFormat(qhwi::Format::eD32Float));
        if(!fogReconstructPipeline||!rebuildFogReconstruct())return false;
    }
    std::size_t materialTextureBytes=0;
    std::vector<qre::RefCountPtr<qhwi::Texture>> materialTextures;
    using FrameMaterialSets=std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2>;
    std::vector<FrameMaterialSets> materialSets;
    std::vector<FrameMaterialSets> shadowMaterialSets;
    std::vector<FrameMaterialSets> depthMaterialSets;
    std::vector<std::array<qhwi::Texture*,5>> rayMaterialMaps;
    std::vector<std::array<qhwi::Texture*,2>> rayThinMaps;
    const float anisotropy=std::max(1.0f,std::min(16.0f,static_cast<float>(device->getLimits().maxAnisotropy)));
    auto sampler = device->createSampler(qhwi::SamplerDesc().setAllFilters(qhwi::Filter::eLinear)
        .setAllAddressModes(qhwi::SamplerAddressMode::eRepeat).setMaxAnisotropy(anisotropy));
    auto upload = device->createCommandList(queue.Get(), {.name = "upload_gltf_geometry", .supportsAutomaticBarriers = true});
    if (!upload) return false;
    upload->begin(); upload->beginTransferPass();
    upload->updateBuffer(vertexBuffer.Get(), 0, positions.data(), positions.size_bytes());
    upload->updateBuffer(indexBuffer.Get(), 0, lodIndices.data(), lodIndices.size()*sizeof(unsigned));
    if(pbr) {
        upload->updateBuffer(instanceBuffer.Get(),0,instanceData.data(),instanceData.size_bytes());
        upload->updateBuffer(localLightBuffer.Get(),0,uploadLights.data(),uploadLights.size_bytes());
        for(auto& buffer:shadowIdentityIds)upload->updateBuffer(buffer.Get(),0,identityIds.data(),identityIds.size()*sizeof(std::uint32_t));
    }
    std::array<qre::RefCountPtr<qhwi::Texture>,3> environmentTextures;
    if(pbr) {
        const std::array<float,4> black{0,0,0,1};
        const PbrEnvironmentImage fallback{1,1,black};
        for(unsigned i=0;i<3;++i) {
            const auto& base=hasEnvironment?(i==0?environment.diffuse:i==1?environment.specular[0]:environment.brdf):fallback;
            const unsigned levels=hasEnvironment&&i==1?static_cast<unsigned>(environment.specular.size()):1;
            environmentTextures[i]=device->createTexture(qhwi::TextureDesc().setName(i==0?"ibl_diffuse":i==1?"ibl_ggx":"ibl_brdf")
                .setWidth(base.width).setHeight(base.height).setMipLevels(levels).setFormat(qhwi::Format::eRgba32Float)
                .setUsage(qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
            if(!environmentTextures[i])return false;
            for(unsigned mip=0;mip<levels;++mip) {
                const auto& level=hasEnvironment&&i==1?environment.specular[mip]:base;
                upload->updateTexture(environmentTextures[i].Get(),0,mip,level.pixels.data(),level.width*16,level.pixels.size_bytes());
            }
        }
        std::cout<<"HDR IBL: "<<(hasEnvironment?"linear RGBA32F, diffuse + GGX + BRDF":"disabled (black fallback)")<<"; specular levels "<<(hasEnvironment?environment.specular.size():1)<<"\n";
    }
    if (pbr) {
        if (!sampler) return false;
        std::map<std::pair<std::filesystem::path,int>,qre::RefCountPtr<qhwi::Texture>> cache;
        std::map<std::pair<std::vector<std::byte>,int>,qre::RefCountPtr<qhwi::Texture>> contentCache;
        std::map<std::pair<std::array<qhwi::Texture*,7>,unsigned>,FrameMaterialSets> descriptorCache;
        std::map<qhwi::Texture*,FrameMaterialSets> casterDescriptorCache;
        std::map<qhwi::Texture*,FrameMaterialSets> depthDescriptorCache;
        for (const auto& draw : pbrDraws) {
            if(materialSets.size()%64==0) {
                MSG pending{};
                while(PeekMessageW(&pending,nullptr,0,0,PM_REMOVE)) {
                    if(pending.message==WM_QUIT)return false;
                    TranslateMessage(&pending);DispatchMessageW(&pending);
                }
                wchar_t progress[128];
                swprintf_s(progress,L"artEngine | Preparing materials %zu / %zu",materialSets.size(),pbrDraws.size());
                SetWindowTextW(window,progress);
            }
            std::array<qhwi::Texture*,7> textureKey{};
            qhwi::DescriptorSetDesc set(materialLayout.Get());
            qhwi::DescriptorSetDesc shadowSet(shadowMaterialLayout.Get());
            for (unsigned slot=0; slot<7; ++slot) {
                const auto& imagePath=slot<5?draw.images[slot]:draw.thin_images[slot-5];
                const bool srgb = slot==0 || slot==4 || slot==5;
                auto key=std::make_pair(imagePath.empty() ? std::filesystem::path(slot==2 ? "__flat_normal" : "__white") : imagePath, slot==2 ? 2 : srgb ? 1 : 0);
                auto found=cache.find(key);
                if(found==cache.end()&&!imagePath.empty()) {
                    std::ifstream file(imagePath,std::ios::binary|std::ios::ate);
                    if(!file)return false;
                    const auto size=file.tellg();if(size<0)return false;
                    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
                    file.seekg(0);if(!file.read(reinterpret_cast<char*>(bytes.data()),size))return false;
                    const auto shared=contentCache.find({bytes,key.second});
                    if(shared!=contentCache.end())found=cache.emplace(key,shared->second).first;
                    else contentCache.emplace(std::make_pair(std::move(bytes),key.second),nullptr);
                }
                if (found==cache.end()) {
                    DecodedImage image;
                    if (imagePath.empty()) {
                        image.width=image.height=1;
                        image.pixels=slot==2 ? std::vector<std::uint8_t>{128,128,255,255} : std::vector<std::uint8_t>{255,255,255,255};
                    } else if (!DecodeImage(imagePath,image)) {
                        std::cerr << "Texture decode failed: " << imagePath << '\n'; return false;
                    }
                    auto mips=BuildMipChain(std::move(image),srgb,slot==2);
                    auto texture=device->createTexture(qhwi::TextureDesc().setWidth(mips[0].width).setHeight(mips[0].height)
                        .setMipLevels(static_cast<std::uint32_t>(mips.size())).setFormat(srgb ? qhwi::Format::eRgba8Srgb : qhwi::Format::eRgba8Unorm)
                        .setUsage(qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
                    if (!texture) return false;
                    for(std::uint32_t mip=0;mip<mips.size();++mip) {
                        const auto& level=mips[mip];
                        materialTextureBytes+=level.pixels.size();
                        upload->updateTexture(texture.Get(),0,mip,level.pixels.data(),level.width*4,level.pixels.size());
                    }
                    found=cache.emplace(key,texture).first;
                    materialTextures.push_back(texture);
                    if(!imagePath.empty())
                        for(auto& [content,value]:contentCache)if(!value){value=texture;break;}
                }
                textureKey[slot]=found->second.Get();
                set.addTexture(slot<5?slot:slot+11,found->second.Get());
                if(slot==0)shadowSet.addTexture(0,found->second.Get());
            }
            set.addSampler(0,sampler.Get());
            set.addTexture(5,shadowTexture.Get());
            for(unsigned i=0;i<3;++i)set.addTexture(10+i,environmentTextures[i].Get());
            set.addTexture(13,aoTexture.Get());
            set.addTexture(14,rayOutput.Get());
            const auto thinIndex=thinIndices[materialSets.size()];
            set.addStructuredBuffer(15,thinBuffer.Get(),48,std::uint64_t(thinIndex)*48,48);
            rayMaterialMaps.push_back({textureKey[0],textureKey[1],textureKey[2],textureKey[3],textureKey[4]});
            rayThinMaps.push_back({textureKey[5],textureKey[6]});
            set.addStructuredBuffer(6,instanceBuffer.Get(),sizeof(PbrInstance));
            set.addStructuredBuffer(8,localLightBuffer.Get(),sizeof(PbrLocalLight));
            auto existing=descriptorCache.find({textureKey,thinIndex});
            if(existing==descriptorCache.end()) {
                FrameMaterialSets descriptors;
                for(std::size_t slot=0;slot<descriptors.size();++slot) {
                    auto frameSet=set;
                    frameSet.addStructuredBuffer(9,clusterBuffers[slot].Get(),sizeof(std::uint32_t));
                    frameSet.addConstantBuffer(3,localConstantBuffers[slot].Get());
                    frameSet.addConstantBuffer(1,sunConstantBuffers[slot].Get());
                    frameSet.addStructuredBuffer(7,visibleIdBuffers[slot].Get(),sizeof(std::uint32_t));
                    descriptors[slot]=device->createDescriptorSet(frameSet);
                    if(!descriptors[slot])return false;
                }
                existing=descriptorCache.emplace(std::make_pair(textureKey,thinIndex),std::move(descriptors)).first;
            }
            materialSets.push_back(existing->second);
            shadowSet.addSampler(0,sampler.Get());
            shadowSet.addStructuredBuffer(6,instanceBuffer.Get(),sizeof(PbrInstance));

            auto depthExisting=depthDescriptorCache.find(textureKey[0]);
            if(depthExisting==depthDescriptorCache.end()) {
                FrameMaterialSets descriptors;
                for(unsigned slot=0;slot<2;++slot){auto frameSet=shadowSet;frameSet.addStructuredBuffer(7,visibleIdBuffers[slot].Get(),sizeof(std::uint32_t));
                    descriptors[slot]=device->createDescriptorSet(frameSet);if(!descriptors[slot])return false;}
                depthExisting=depthDescriptorCache.emplace(textureKey[0],std::move(descriptors)).first;
            }
            depthMaterialSets.push_back(depthExisting->second);

            auto caster=casterDescriptorCache.find(textureKey[0]);
            if(caster==casterDescriptorCache.end()) {
                FrameMaterialSets descriptors;
                for(unsigned slot=0;slot<2;++slot){auto frameSet=shadowSet;frameSet.addStructuredBuffer(7,shadowIdentityIds[slot].Get(),sizeof(std::uint32_t));
                    descriptors[slot]=device->createDescriptorSet(frameSet);if(!descriptors[slot])return false;}
                caster=casterDescriptorCache.emplace(textureKey[0],std::move(descriptors)).first;
            }
            shadowMaterialSets.push_back(caster->second);
        }
        std::cout<<"Shared descriptor sets: "<<descriptorCache.size()*2<<" receiver (two frame slots), "<<casterDescriptorCache.size()*2<<" caster\n";
        std::cout << "PBR prepared: " << materialSets.size() << " draws, " << materialTextures.size() << " textures (including defaults)\n";
    }
    upload->endTransferPass(); upload->end();
    qhwi::CommandList* uploads[] = {upload.Get()}; queue->executeCommandLists(1, uploads); queue->waitForIdle();
    upload=nullptr;
    queue->reclaimResources();

    TreeWind treeWind;
    if(pbr&&!treeWind.Initialize(device.Get(),queue.Get(),vertexBuffer.Get(),positions,unsigned(floatsPerVertex),indices,pbrDraws)) {
        std::cerr<<"Tree wind initialization failed\n";return false;
    }
    lighting.wind.vertices=treeWind.Count();
    lighting.wind.enabled=setting("ART_TREE_WIND",1,0,1)>0;
    lighting.wind.strength=setting("ART_WIND_STRENGTH",.025f,0,.08f);
    lighting.wind.speed=setting("ART_WIND_SPEED",1,0,5);
    lighting.wind.direction=setting("ART_WIND_DIRECTION",0,-180,180);
    float windTime=0;const float fixedWindTime=setting("ART_WIND_TIME",-1,-1,100000);
    std::uint64_t windDispatches=0;
    std::cout<<"Tree wind: "<<treeWind.Count()<<" unique vertices\n";
    const auto ensureRayScene=[&](std::uint64_t revision) {
        auto& rt=lighting.ray;
        if(!depthPrepassActive){rt.status="Raster fallback: shared depth prepass disabled";return;}
        if(!rt.available||(!rt.shadows&&!rt.reflections&&!rt.volume_shadows))return;
        if(!rt.ready&&!rayAttempted) {
            rayAttempted=true;queue->waitForIdle();rayScene=std::make_unique<RayTracingScene>();
            const auto budget=std::uint64_t(setting("ART_RT_MEMORY_MB",2048,16,8192))*1024*1024;
            rt.ready=rayScene->Initialize(device.Get(),queue.Get(),vertexBuffer.Get(),indexBuffer.Get(),instanceBuffer.Get(),gpuStride,
                unsigned(positions.size()/floatsPerVertex),indices,pbrDraws,instanceData,instanceActive,rayMaterialMaps,rayThinMaps,budget)&&
                rayScene->InitializeLighting(sampler.Get(),{environmentTextures[0].Get(),environmentTextures[1].Get(),environmentTextures[2].Get()},
                    {fogConstants[0].Get(),fogConstants[1].Get()},linearDepth.Get(),rayOutput.Get(),shadowTexture.Get());
            rt.status=rt.ready?"Hardware rays active (alpha-aware, one-bounce GGX)":"Raster fallback: "+rayScene->Error();
            std::cout<<"Ray tracing: "<<rt.status<<"\n";
            if(!rt.ready){queue->waitForIdle();rayScene.reset();}
            rayRevision=revision;
        } else if(rt.ready&&revision!=rayRevision) {
            rt.ready=rayScene->Rebuild(instanceData,instanceActive);rayRevision=revision;
            if(!rt.ready)rt.status="Raster fallback after TLAS update failure: "+rayScene->Error();
        }
    };

    const auto* vsyncText=std::getenv("ART_VSYNC");
    const bool vsync=vsyncText && vsyncText[0] && std::strcmp(vsyncText,"0")!=0;
    std::cout<<"Presentation: VSync "<<(vsync?"ON":"OFF (uncapped)")<<"\n";
    std::cout<<"Depth prepass: "<<(depthPrepassActive?"ON":"OFF")<<"; automated spin: "
        <<(EnvironmentEnabled("ART_VIEWER_SPIN_TEST")?"ON":"OFF")<<std::endl;
    auto swapchainDescription = qhwi::ext::SwapchainDesc()
        .setNumImages(2)
        .setName("artEngine_qhwi_swapchain")
        .setAutomaticBarriers(true)
        .setVsync(vsync);
    std::unique_ptr<qhwi::ext::Swapchain> swapchain(
        device->createSwapchain(queue.Get(), swapchainDescription));
    if (!swapchain) return false;

    swapchain->acquireNextImage();
    auto commandList = device->createCommandList(queue.Get(),
        {.name = "clear_frame", .supportsAutomaticBarriers = true});
    if (!commandList) return false;
    commandList->begin();
    qhwi::ColorAttachmentDescription attachment{
        .loadOp = qhwi::AttachmentLoadOp::eClear,
        .storeOp = qhwi::AttachmentStoreOp::eStore};
    attachment.setTexture(swapchain->getCurrentImage());
    attachment.setClearValue({.rgba = {0.05f, 0.15f, 0.35f, 1.0f}});
    qhwi::DepthStencilAttachmentDescription depthAttachment;
    depthAttachment.setTexture(depthTexture.Get()).setDepthLoadOp(qhwi::AttachmentLoadOp::eClear)
        .setDepthStoreOp(qhwi::AttachmentStoreOp::eDontCare).setClearValue({.depth = 1.0f});
    commandList->beginRenderPass(1, &attachment, &depthAttachment);
    commandList->setViewport({.w = static_cast<float>(initialWidth), .h = static_cast<float>(initialHeight)});
    commandList->setScissor({.w = initialWidth, .h = initialHeight});
    commandList->endRenderPass();
    commandList->setState(swapchain->getCurrentImage(), qhwi::TextureState_Present);
    commandList->end();
    qhwi::CommandList* submitted[] = {commandList.Get()};
    queue->executeCommandLists(1, submitted, nullptr, swapchain.get());
    swapchain->presentImage(queue.Get());
    queue->waitForIdle();
    // Initialization lists retain resource references too. Release the clear
    // list now so it cannot keep an old swapchain image alive on resize.
    commandList=nullptr;
    queue->reclaimResources();

    const char* durationText = std::getenv("ART_VIEWER_DURATION_MS");
    const auto duration = durationText && durationText[0] ? std::strtoul(durationText, nullptr, 10) : 3000UL;
    bool running = true;
    UINT pendingWidth = initialWidth;
    UINT pendingHeight = initialHeight;
#ifdef ART_VIEWER_UI
    PerformanceOverlay overlay;
    if(!overlay.Initialize(device.Get(),queue.Get(),window)) {
        std::cerr << "Dear ImGui QHWI overlay initialization failed\n";
        DestroyWindow(window); return false;
    }
    std::cout << "Dear ImGui performance overlay initialized (QHWI)\n";
    ViewerMetrics metrics;
    metrics.vsync=vsync;
    metrics.draws=pbrDraws.size();metrics.vertices=positions.size()/floatsPerVertex;
    metrics.triangles=indices.size()/3;metrics.textures=materialTextures.size();
    for(const auto& draw:pbrDraws) {
        metrics.instances+=draw.instance_count;
        metrics.submitted_triangles+=std::size_t(draw.index_count/3)*draw.instance_count;
    }
    metrics.geometry_bytes=positions.size_bytes()+lodIndices.size()*sizeof(unsigned)+(pbr?instanceData.size_bytes():0);metrics.texture_bytes=materialTextureBytes;
#else
    struct { std::size_t visible_instances=0,visible_batches=0,submitted_triangles=0;float visibility_ms=0,cluster_ms=0,scene_ms=0,cull_ms=0,shadow_ms=0,frame_ms=0,record_ms=0,fence_ms=0,present_ms=0,gpu_ms=0;bool gpu_ready=false;unsigned width=0,height=0; } metrics;
#endif
    std::uint64_t atlasSkippedFrames=0,atlasRequiredFrames=0;
    std::array<double,8> cpuTaskMs{};
    struct CpuTaskTimer {
        double& total;
        std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now();
        ~CpuTaskTimer(){total+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();}
    };
    auto previousTick = std::chrono::steady_clock::now();
    // Fence-protected, nested explicit GPU scopes: frame, depth, AO, composition.
    std::array<std::array<qre::RefCountPtr<qhwi::TimerQuery>,4>,2> taskQueries;
    std::array<std::array<bool,4>,2> taskSubmitted{};
    std::array<double,8> taskGpuSum{};
    std::array<unsigned,8> taskGpuCount{};
    std::array<float,4> taskGpuLast{};
    for(auto& slot:taskQueries)for(auto& q:slot)q=device->createTimerQuery();
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> windQueries;
    std::array<bool,2> windSubmitted{};double windGpuSum=0;unsigned windGpuCount=0;
    for(auto& query:windQueries)query=device->createTimerQuery();
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> gpuQueries;
    std::array<bool,2> querySubmitted{},shadowSubmitted{};
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> clusterQueries;
    std::array<bool,2> clusterSubmitted{};
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> rayQueries;
    std::array<bool,2> raySubmitted{};
    for(auto& query:rayQueries)query=device->createTimerQuery();
    for(auto& query:clusterQueries)query=device->createTimerQuery();
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> shadowQueries;
    for(auto& query:shadowQueries)query=device->createTimerQuery();
    for(auto& query:gpuQueries) query=device->createTimerQuery();
    std::array<qre::RefCountPtr<qhwi::Fence>,2> frameFences;
    std::array<qre::RefCountPtr<qhwi::CommandList>,2> frameLists;
    for (auto& fence : frameFences) {
        fence=device->createFence(qhwi::FenceState_Signaled,"viewer_frame_fence");
        if(!fence) { DestroyWindow(window); return false; }
    }
    std::size_t frameSlot=0;
    std::vector<std::array<float,3>> drawCenters(pbrDraws.size());
    std::vector<std::size_t> drawOrder(pbrDraws.size());
    std::vector<float> drawDepths(pbrDraws.size());
    const bool prepareDraws=setting("ART_DRAW_PREP",1,0,1)>0;
    DrawPreparation preparedDraws(pbrDraws.size(),[&](auto i){return pbrDraws[i].alpha_blend;});
    BindingStatistics bindingStatistics;
    double preparationMs=0;
    for(std::size_t draw=0;draw<pbrDraws.size();++draw) {
        drawOrder[draw]=draw;
        const auto& range=pbrDraws[draw];
        if(!instances.empty()){drawCenters[draw]=range.center;continue;}
        for(std::size_t index=range.first_index;index<range.first_index+range.index_count;++index)
            for(std::size_t axis=0;axis<3;++axis) drawCenters[draw][axis]+=positions[std::size_t(indices[index])*floatsPerVertex+axis]/range.index_count;
    }
    const char* capturePath=std::getenv("ART_VIEWER_CAPTURE");
    if(capturePath&&!capturePath[0])capturePath=nullptr;
    qre::RefCountPtr<qhwi::Buffer> captureBuffer;
    qre::RefCountPtr<qhwi::Buffer> depthReadback;
    std::array<qre::RefCountPtr<qhwi::Buffer>,3> aoReadbacks;
    std::array<unsigned,3> aoReadbackWidth{},aoReadbackHeight{},aoReadbackPitch{};
    unsigned depthReadbackWidth=0,depthReadbackHeight=0,depthReadbackPitch=0;
    unsigned captureWidth=0,captureHeight=0,capturePitch=0;
    // Cache exact mesh-local bounds once, then transform them per primitive instance.
    std::map<std::pair<std::uint32_t,std::uint32_t>,VisibilityBounds> localBoundsCache;
    std::vector<VisibilityBounds> instanceBounds;
    std::vector<VisibilityBounds> boundsByInstance(instanceData.size());
    std::vector<VisibilityBounds> localBoundsByInstance(instanceData.size());
    std::vector<VisibilityBatch> visibilityBatches;
    instanceBounds.reserve(maximumVisibleIds);
    for(const auto& draw:pbrDraws) {
        const auto key=std::make_pair(draw.first_index,draw.index_count);
        auto found=localBoundsCache.find(key);
        if(found==localBoundsCache.end()) {
            std::array<float,3> lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};
            for(std::size_t i=draw.first_index;i<std::size_t(draw.first_index)+draw.index_count;++i)
                for(unsigned d=0;d<3;++d) {
                    const float value=positions[std::size_t(indices[i])*floatsPerVertex+d];
                    lo[d]=std::min(lo[d],value);hi[d]=std::max(hi[d],value);
                }
            VisibilityBounds bounds;
            for(unsigned d=0;d<3;++d){bounds.center[d]=(lo[d]+hi[d])*0.5f;bounds.extent[d]=(hi[d]-lo[d])*0.5f;}
            if(draw.wind_root_height[1]>0) {
                // Maximum allowed bend is 8% of full tree height, in local XZ.
                bounds.extent[0]+=.08f*draw.wind_root_height[1];bounds.extent[2]+=.08f*draw.wind_root_height[1];
            }
            found=localBoundsCache.emplace(key,bounds).first;
        }
        visibilityBatches.push_back({draw.first_instance,draw.instance_count,instanceBounds.size()});
        for(std::size_t i=draw.first_instance;i<std::size_t(draw.first_instance)+draw.instance_count;++i) {
            localBoundsByInstance[i]=found->second;
            boundsByInstance[i]=TransformVisibilityBounds(found->second,instanceData[i].values);
            instanceBounds.push_back(boundsByInstance[i]);
        }
    }
    std::vector<float> instanceScales(instanceData.size());
    const auto updateScale=[&](std::size_t id){float norm=0;for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c){float v=instanceData[id].values[r*4+c];norm+=v*v;}instanceScales[id]=std::sqrt(norm);};
    for(std::size_t i=0;i<instanceData.size();++i)updateScale(i);
    auto refreshInstanceBounds=[&](std::uint32_t instance) {
        updateScale(instance);
        boundsByInstance[instance]=TransformVisibilityBounds(localBoundsByInstance[instance],instanceData[instance].values);
        for(const auto& batch:visibilityBatches)if(instance>=batch.first_instance&&instance<batch.first_instance+batch.count) {
            instanceBounds[batch.first_bound+instance-batch.first_instance]=boundsByInstance[instance];
            break;
        }
    };
    const auto hiddenSky=[&](std::size_t b){return lighting.sky.enabled&&lighting.sky.replace_imported&&pbrDraws[b].sky_geometry;};
    const bool occlusionEnabled=pbr&&depthPrepassActive&&setting("ART_OCCLUSION_CULL",1,0,1)>0;
    GpuVisibility gpuVisibility;
    std::vector<std::array<unsigned,4>> gpuDraws(pbrDraws.size());
    if(occlusionEnabled&&(!gpuVisibility.Initialize(device.Get(),unsigned(pbrDraws.size()),unsigned(instanceData.size()),readShader)||
        !gpuVisibility.Resize(initialWidth,initialHeight,linearDepth.Get(),visibleIdBuffers)))return false;
    std::vector<VisibilityBatch> casterBatches=visibilityBatches;
    std::vector<std::uint32_t> casterScratch;casterScratch.reserve(maximumVisibleIds);
    std::vector<VisibilityBounds> rasterReceiverBounds;
    bool previousSkyReplacement=lighting.sky.enabled&&lighting.sky.replace_imported;
    auto updateCasterBounds=[&](){
        LightVector lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};bool any=false;
        for(std::size_t b=0;b<visibilityBatches.size();++b){if(pbrDraws[b].material[10]>.5f||hiddenSky(b))continue;
            const auto& batch=visibilityBatches[b];for(std::size_t i=0;i<batch.count;++i){if(!instanceActive[batch.first_instance+i])continue;const auto& bound=instanceBounds[batch.first_bound+i];
                for(unsigned d=0;d<3;++d){lo[d]=std::min(lo[d],bound.center[d]-bound.extent[d]);hi[d]=std::max(hi[d],bound.center[d]+bound.extent[d]);}any=true;}}
        if(any){sceneMinimum=lo;sceneMaximum=hi;}
    };
    if(shadowPlanner)updateCasterBounds();
    ShadowAtlasCache shadowCache;
    std::array<FrustumPlanes,4> cachedReceiverPlanes{};
    std::uint64_t casterRevision=1,shadowUpdates=0,shadowHits=0,shadowSelected=0,shadowPotential=0,casterOnlyInvalidations=0;
    std::vector<std::uint32_t> shadowVisibleIds;
    std::array<std::vector<VisibilityRange>,4> shadowRanges;
    bool frustumCulling=true;
    if(const auto* setting=std::getenv("ART_FRUSTUM_CULLING"))frustumCulling=std::strcmp(setting,"0")!=0;
    SceneSettingsSession sceneSettings;
    if(pbr&&(!std::getenv("ART_SCENE_SETTINGS")||EnvironmentEnabled("ART_SCENE_SETTINGS"))) {
        if(const auto* source=std::getenv("ART_SCENE_PATH")) {
            const auto* overrideFile=std::getenv("ART_SETTINGS_FILE");
            sceneSettings.Open(std::filesystem::path(source),overrideFile?std::filesystem::path(overrideFile):std::filesystem::path{},lighting,frustumCulling,camera);
            lighting.clustered=lighting.cluster_available&&lighting.clustered;lighting.ibl=hasEnvironment&&lighting.ibl;
        }
    }
    if(pbr&&EnvironmentEnabled("ART_FORCE_RT_FEATURES")){
        lighting.ray.shadows=true;lighting.ray.reflections=true;lighting.ray.volume_shadows=true;
        sceneSettings.AdoptRuntimeOverrides(lighting,frustumCulling,camera);
    }
    std::vector<std::uint32_t> visibleIds;visibleIds.reserve(maximumVisibleIds);
    std::vector<VisibilityRange> visibleRanges;
    std::uint32_t selectedInstance=std::numeric_limits<std::uint32_t>::max();
#ifdef ART_VIEWER_UI
    SceneEditingState editing;
#endif
    const bool lockCamera=EnvironmentEnabled("ART_VIEWER_LOCK_CAMERA");
    ensureRayScene(casterRevision);
    const ULONGLONG deadline = duration ? GetTickCount64()+duration : std::numeric_limits<ULONGLONG>::max();
    const unsigned benchmarkFrames=unsigned(setting("ART_BENCHMARK_FRAMES",0,0,10000));
    const float benchmarkYaw=camera.yaw;
    const auto measurementStart=std::chrono::steady_clock::now();
    std::uint64_t measuredFrames=0,graphFrames=0,titleFrames=0;
    const bool shadowSelfTest=EnvironmentEnabled("ART_VIEWER_SHADOW_TEST");
    const bool demandSelfTest=EnvironmentEnabled("ART_CASCADE_DEMAND_TEST");
    const std::size_t shadowReadbackBytes=std::size_t(shadowSize)*shadowSize*4;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> shadowReadbacks;
    std::array<bool,2> shadowCopied{};
    if(shadowSelfTest)for(auto& buffer:shadowReadbacks) {
        buffer=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDownload)
            .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(shadowReadbackBytes).setAutomaticBarriers(true));
        if(!buffer)return false;
    }
    const bool resizeSelfTest=EnvironmentEnabled("ART_VIEWER_RESIZE_TEST");
    // Stay within the actual desktop instead of requesting two sizes that Windows
    // can clamp to the same work-area dimensions on a small/remote display.
    const std::array<std::array<unsigned,2>,2> resizeTargets{{
        {std::max(200u,std::min(1024u,initialWidth*3/4)),std::max(150u,std::min(768u,initialHeight*3/4))},
        {std::max(160u,std::min(800u,initialWidth*5/8)),std::max(120u,std::min(600u,initialHeight/2))}}};
    std::array<bool,2> verifiedResizes{};
    auto titleStart=measurementStart;
    while (running && GetTickCount64() < deadline) {
#ifdef ART_VIEWER_TRACY
        ZoneScopedN("Viewer frame");
#endif
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) running = false;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!running) break;
        RECT currentClient{};
        GetClientRect(window,&currentClient);
        const UINT currentWidth=static_cast<UINT>(currentClient.right);
        const UINT currentHeight=static_cast<UINT>(currentClient.bottom);
        // WM_SIZE is often sent synchronously, so inspect the real client size
        // instead of assuming it will appear in PeekMessage's posted messages.
        if (!IsIconic(window) && currentWidth && currentHeight && (currentWidth!=pendingWidth || currentHeight!=pendingHeight)) {
            pendingWidth=currentWidth; pendingHeight=currentHeight;
            if(resizeSelfTest)for(unsigned i=0;i<2;++i)if(currentWidth==resizeTargets[i][0]&&currentHeight==resizeTargets[i][1])verifiedResizes[i]=true;
            if(!memorySession.backend.Drain()){DestroyWindow(window);return false;}
            queue->waitForIdle();
            frameLists={};
            queue->reclaimResources();
            const auto surface = qhwi::ext::toWindowSurface(window,
                static_cast<int>(pendingWidth), static_cast<int>(pendingHeight));
            device->setWindowSurface(surface);
            swapchain->resize(surface);
            depthTexture = createDepthTexture(pendingWidth, pendingHeight);
            if(pbr){linearDepth=createLinearDepth(pendingWidth,pendingHeight);aoTexture=createAo(pendingWidth,pendingHeight);rayOutput=createRayOutput(pendingWidth,pendingHeight);halfFog=createHalfFog(pendingWidth,pendingHeight);}
            if (!depthTexture||(pbr&&!linearDepth)) {
                DestroyWindow(window);
                return false;
            }
            if(pbr) {
                if(occlusionEnabled&&!gpuVisibility.Resize(pendingWidth,pendingHeight,linearDepth.Get(),visibleIdBuffers))return false;
                if(!aoTexture||!rayOutput||!halfFog||!rebuildAoSet()||!rebuildFogSet()||!rebuildRayClear()||!rebuildFogReconstruct())return false;
                if(rayScene&&lighting.ray.ready&&!rayScene->SetTargets(linearDepth.Get(),rayOutput.Get(),shadowTexture.Get()))return false;
                std::map<qhwi::DescriptorSet*,qre::RefCountPtr<qhwi::DescriptorSet>> resizedSets;
                std::vector<qre::RefCountPtr<qhwi::DescriptorSet>> retainedSets;
                for(auto& pair:materialSets)for(auto& set:pair) {
                    if(const auto found=resizedSets.find(set.Get());found!=resizedSets.end()){set=found->second;continue;}
                    auto* old=set.Get();retainedSets.push_back(set);
                    auto description=*set->desc();
                    description.bindings.erase(std::remove_if(description.bindings.begin(),description.bindings.end(),[](const auto& b){return b->shaderRegister()==13||b->shaderRegister()==14;}),description.bindings.end());
                    description.addTexture(13,aoTexture.Get());
                    description.addTexture(14,rayOutput.Get());
                    set=device->createDescriptorSet(description);
                    if(!set)return false;
                    resizedSets.emplace(old,set);
                }
            }
        }
        if(IsIconic(window)) {
            camera.Update({.focused=false},0);
            previousTick=std::chrono::steady_clock::now();
            Sleep(10); continue;
        }
        if (running) {
            const auto now = std::chrono::steady_clock::now();
            const float step = std::chrono::duration<float>(now - previousTick).count();
            previousTick = now;
            if(lighting.sun_animation) {
                lighting.sun_phase=std::fmod(lighting.sun_phase+step*6.28318530718f/std::max(30.f,lighting.sun_day_seconds),6.28318530718f);
                lighting.azimuth=lighting.sun_phase*57.2957795131f-180.f;
                lighting.elevation=std::max(-12.f,78.f*std::sin(lighting.sun_phase));
            }
            CameraFrameInput input{};
            if (fly) {
                input=cameraInput.Consume();
#ifdef ART_VIEWER_UI
                if(PerformanceOverlay::WantsKeyboard()) {
                    input.forward=input.right=input.up=input.look_right=input.look_up=0;input.reset=input.select=input.delete_selected=false;
                }
#endif
                if(benchmarkFrames>1){input={};camera.yaw=benchmarkYaw+6.28318530718f*float(measuredFrames)/float(benchmarkFrames-1);}
                else if(EnvironmentEnabled("ART_VIEWER_SPIN_TEST")) {
                    input={};input.focused=true;input.look_right=1;
                    camera.Update(input,step);
                } else if(!lockCamera)camera.Update(input,step);
            }
            metrics.frame_ms=step*1000;metrics.width=pendingWidth;metrics.height=pendingHeight;
            if(EnvironmentEnabled("ART_AO_SELF_TEST"))
                lighting.ambient_occlusion=measuredFrames>=10&&measuredFrames<20?AmbientOcclusionRequest::Ssao:AmbientOcclusionRequest::Off;
            if(cascadeSelfTest&&measuredFrames==12)camera.position[0]+=.015f;
            bool casterMoved=cascadeSelfTest&&measuredFrames==18;
            if(casterMoved){const auto testInstance=static_cast<std::uint32_t>(instanceData.size()>1?1:0);instanceData[testInstance].values[3]+=.03f;++casterRevision;
                refreshInstanceBounds(testInstance);
                updateCasterBounds();}
            const auto [cameraX,cameraY,cameraZ] = camera.position;
            const float yaw = camera.yaw, pitch = camera.pitch;
            const float cy=std::cos(yaw), sy=std::sin(yaw), cp=std::cos(pitch), sp=std::sin(pitch);
            const std::array<float,16> cameraConstants{
                cameraX,cameraY,cameraZ,static_cast<float>(pendingWidth)/pendingHeight,
                cy,0,sy,instances.empty()?0.005f:0.0001f,
                -sy*sp,cp,cy*sp,0,
                sy*cp,sp,-cy*cp,0};
            if(measuredFrames==0&&EnvironmentEnabled("ART_FOG")&&!sceneSettings.Loaded()) {
                auto& fog=lighting.fog;fog.count=unsigned(setting("ART_FOG_COUNT",1.f,1.f,3.f));fog.show_bounds=false;
                fog.placement_distance=setting("ART_FOG_DISTANCE",.01f,-20.f,20.f);
                auto& box=fog.boxes[0];box.size.fill(setting("ART_FOG_SIZE",.01f,.00001f,40.f));
                box.density=setting("ART_FOG_DENSITY",150.f,0,100000.f);
                if(const auto* color=std::getenv("ART_FOG_COLOR")) {
                    float r,g,b;if(std::sscanf(color,"%f,%f,%f",&r,&g,&b)==3&&std::isfinite(r)&&std::isfinite(g)&&std::isfinite(b))
                        box.color={std::clamp(r,0.f,1.f),std::clamp(g,0.f,1.f),std::clamp(b,0.f,1.f)};
                }
                for(unsigned a=0;a<3;++a)box.position[a]=cameraConstants[a]+cameraConstants[12+a]*fog.placement_distance;
                for(unsigned i=1;i<fog.count;++i)fog.boxes[i]=box;
                std::cout<<"Fog box placed: "<<box.position[0]<<","<<box.position[1]<<","<<box.position[2]
                    <<" size="<<box.size[0]<<" density="<<box.density<<"\n";
            }
            const auto fenceStart=std::chrono::steady_clock::now();
            {
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Frame fence wait");
#endif
                if (frameFences[frameSlot]->wait().code!=qhwi::ResultCode::eSuccess) { DestroyWindow(window); return false; }
                memorySession.backend.SlotWaitSucceeded(frameSlot);
            }
            metrics.fence_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-fenceStart).count();
            metrics.wind_ms=0;
            if(windSubmitted[frameSlot]) {
                float seconds=0;
                if(device->getTimerQueryTimeInSec(windQueries[frameSlot].Get(),queue.Get(),false,seconds)) {
                    metrics.wind_ms=seconds*1000;windGpuSum+=metrics.wind_ms;++windGpuCount;
                }
                windSubmitted[frameSlot]=false;
            }
            for(unsigned i=0;i<4;++i) {
                float seconds=0;
                taskGpuLast[i]=0;
                if(taskQueries[frameSlot][i]&&taskSubmitted[frameSlot][i]&&
                    device->getTimerQueryTimeInSec(taskQueries[frameSlot][i].Get(),queue.Get(),false,seconds)) {
                    taskGpuLast[i]=seconds*1000;taskGpuSum[i]+=seconds*1000;++taskGpuCount[i];
                }
                taskSubmitted[frameSlot][i]=false;
            }
            if(gpuQueries[frameSlot] && querySubmitted[frameSlot]) {
                float seconds=0;
                if(device->getTimerQueryTimeInSec(gpuQueries[frameSlot].Get(),queue.Get(),false,seconds)) {
                    metrics.scene_ms=metrics.gpu_ms=seconds*1000;metrics.gpu_ready=true;
                }
            }
            if(shadowQueries[frameSlot]&&shadowSubmitted[frameSlot]) {
                float seconds=0;
                if(device->getTimerQueryTimeInSec(shadowQueries[frameSlot].Get(),queue.Get(),false,seconds))metrics.shadow_ms=seconds*1000;
            } else metrics.shadow_ms=0;
            if(clusterQueries[frameSlot]&&clusterSubmitted[frameSlot]) {
                float seconds=0;
                if(device->getTimerQueryTimeInSec(clusterQueries[frameSlot].Get(),queue.Get(),false,seconds))metrics.cluster_ms=seconds*1000;
            } else metrics.cluster_ms=0;
            if(rayQueries[frameSlot]&&raySubmitted[frameSlot]) {
                float seconds=0;
                if(device->getTimerQueryTimeInSec(rayQueries[frameSlot].Get(),queue.Get(),false,seconds))lighting.ray.lighting_ms=seconds*1000;
            } else lighting.ray.lighting_ms=0;
            metrics.gpu_ms=taskGpuLast[0];
            if(taskGpuLast[0]>0) {
                const float other[]{metrics.cluster_ms,metrics.shadow_ms,lighting.ray.lighting_ms,std::max(0.f,metrics.scene_ms-taskGpuLast[3])};
                for(unsigned i=0;i<4;++i){taskGpuSum[4+i]+=other[i];++taskGpuCount[4+i];}
            }
#ifdef ART_VIEWER_UI
            metrics.visibility_ms=occlusionEnabled?gpuVisibility.LastMilliseconds():0;
            metrics.depth_ms=taskGpuLast[1];metrics.ao_ms=taskGpuLast[2];metrics.composition_ms=taskGpuLast[3];
#endif
            // Retire completed queue references every frame. Reuse this slot's
            // allocator only after its fence and timestamp reads have completed.
            queue->reclaimResources();
            frameFences[frameSlot]->reset();
            const auto recordStart=std::chrono::steady_clock::now();
#ifdef ART_VIEWER_UI
            {
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Dear ImGui build");
#endif
                if(input.select&&pendingWidth&&pendingHeight) {
                    const float x=(2.f*(input.select_x+.5f)/pendingWidth-1.f)*.75f*cameraConstants[3];
                    const float y=(1.f-2.f*(input.select_y+.5f)/pendingHeight)*.75f;
                    std::array<float,3> ray{cameraConstants[12]+cameraConstants[4]*x+cameraConstants[8]*y,
                        cameraConstants[13]+cameraConstants[5]*x+cameraConstants[9]*y,
                        cameraConstants[14]+cameraConstants[6]*x+cameraConstants[10]*y};
                    const float length=std::sqrt(ray[0]*ray[0]+ray[1]*ray[1]+ray[2]*ray[2]);
                    if(length>0)for(auto& value:ray)value/=length;
                    auto pickable=instanceActive;
                    for(std::size_t b=0;b<pbrDraws.size();++b)if(hiddenSky(b)) {
                        const auto& draw=pbrDraws[b];
                        for(std::size_t i=draw.first_instance;i<std::min(pickable.size(),std::size_t(draw.first_instance)+draw.instance_count);++i)pickable[i]=0;
                    }
                    editing.selected=SelectBoundsByRay(boundsByInstance,pickable,{cameraX,cameraY,cameraZ},ray);
                    if(editing.selected!=SceneEditingState::no_selection) {
                        for(unsigned axis=0;axis<3;++axis)editing.translation[axis]=instanceData[editing.selected].values[axis*4+3];
                    }
                }
                if(input.delete_selected&&editing.selected!=SceneEditingState::no_selection)editing.delete_requested=true;
                if(!hideOverlay)overlay.NewFrame(metrics,cameraInput.IsLooking(),lighting,frustumCulling,editing,cameraConstants,sceneSettings.Status());
            }
            bool edited=false;
            if(editing.selected!=SceneEditingState::no_selection&&editing.translation_changed) {
                for(unsigned axis=0;axis<3;++axis)instanceData[editing.selected].values[axis*4+3]=editing.translation[axis];
                refreshInstanceBounds(editing.selected);editing.translation_changed=false;edited=true;
            }
            if(editing.selected!=SceneEditingState::no_selection&&editing.delete_requested) {
                instanceActive[editing.selected]=0;++editing.deleted;editing.selected=SceneEditingState::no_selection;
                editing.delete_requested=false;edited=true;
            }
            if(edited) {++casterRevision;casterMoved=true;updateCasterBounds();}
            selectedInstance=editing.selected;
#endif
            sceneSettings.Tick(lighting,frustumCulling,camera,GetTickCount64());
            const auto cullingStart=std::chrono::steady_clock::now();
            {
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("CPU frustum culling");
#endif
                SelectVisibleInstances(CameraFrustum(cameraConstants),visibilityBatches,instanceBounds,
                    frustumCulling,instanceActive,visibleIds,visibleRanges);
            }
            const auto preparationStart=std::chrono::steady_clock::now();
            for(std::size_t b=0;b<pbrDraws.size();++b){
                const auto range=visibleRanges[b];float nearest=20,scale=0;
                const bool reducible=lodChains[b].levels[2].count<lodChains[b].levels[0].count;
                if(!prepareDraws||reducible)
                for(unsigned j=0;j<range.count;++j){unsigned id=visibleIds[range.first+j];const auto& bound=boundsByInstance[id];
                    float z=0,r=0,norm=0;
                    for(unsigned d=0;d<3;++d){z+=(bound.center[d]-cameraConstants[d])*cameraConstants[12+d];r+=std::abs(cameraConstants[12+d])*bound.extent[d];
                        if(!prepareDraws)for(unsigned a=0;a<3;++a){float v=instanceData[id].values[d*4+a];norm+=v*v;}}
                    nearest=std::min(nearest,z-r);scale=std::max(scale,prepareDraws?instanceScales[id]:std::sqrt(norm));}
                selectedLods[b]=lodChains[b].levels[ChooseMeshLod(lodChains[b],scale,nearest,pendingHeight,lodPixels)];
                lodSavedTriangles+=std::uint64_t((pbrDraws[b].index_count-selectedLods[b].count)/3)*range.count;
                gpuDraws[b]={selectedLods[b].count,selectedLods[b].first,range.first,hiddenSky(b)?0:range.count};
            }
            if(prepareDraws)preparedDraws.Update([&](auto b){return visibleRanges[b].count&&!hiddenSky(b);},[&](auto b){
                const auto& center=drawCenters[b];return (center[0]-cameraX)*sy*cp+(center[1]-cameraY)*sp-(center[2]-cameraZ)*cy*cp;});
            preparationMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-preparationStart).count();
            ++lodFrames;
            if(occlusionEnabled&&!gpuVisibility.Upload(queue.Get(),unsigned(frameSlot),casterRevision,boundsByInstance,gpuDraws))return false;
            metrics.cull_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-cullingStart).count();
            metrics.visible_instances=visibleIds.size();metrics.visible_batches=0;metrics.submitted_triangles=0;
            for(std::size_t draw=0;draw<visibleRanges.size();++draw) {
                if(visibleRanges[draw].count)++metrics.visible_batches;
                metrics.submitted_triangles+=std::size_t(selectedLods[draw].count/3)*visibleRanges[draw].count;
            }
#ifdef ART_VIEWER_TRACY
            QHWI_GPU_NEWFRAME(queue.Get());
#endif
            swapchain->acquireNextImage();
            if(!frameLists[frameSlot])
                frameLists[frameSlot] = device->createCommandList(queue.Get(),
                    {.name = "viewer_frame", .supportsAutomaticBarriers = true});
            auto& frameCommandList=frameLists[frameSlot];
            const auto beginGpuTask=[&](unsigned i){auto& q=taskQueries[frameSlot][i];if(q){frameCommandList->resetTimerQueryPool(q.Get());frameCommandList->beginTimerQuery(q.Get());}};
            const auto endGpuTask=[&](unsigned i){auto& q=taskQueries[frameSlot][i];if(q){frameCommandList->endTimerQuery(q.Get());frameCommandList->resolveTimerQueryData(q.Get());taskSubmitted[frameSlot][i]=true;}};

            if (!frameCommandList) {
                DestroyWindow(window);
                return false;
            }
            frameCommandList->begin();
            beginGpuTask(0);
            if(casterMoved){frameCommandList->beginTransferPass();frameCommandList->updateBuffer(instanceBuffer.Get(),0,instanceData.data(),instanceData.size_bytes());frameCommandList->endTransferPass();frameCommandList->setState(instanceBuffer.Get(),qhwi::BufferState_VertexShader_StorageRead);}
            if(pbr&&!visibleIds.empty()) {
                frameCommandList->beginTransferPass();
                frameCommandList->updateBuffer(visibleIdBuffers[frameSlot].Get(),0,visibleIds.data(),visibleIds.size()*sizeof(std::uint32_t));
                frameCommandList->endTransferPass();
                frameCommandList->setState(visibleIdBuffers[frameSlot].Get(),qhwi::BufferState_VertexShader_StorageRead);
            }
#ifdef ART_VIEWER_UI
            if(!hideOverlay&&!overlay.Upload(frameCommandList.Get(),frameSlot)) {queue->waitForIdle();DestroyWindow(window);return false;}
#endif
            if(shadowSelfTest) {
                lighting.shadows=measuredFrames<15||measuredFrames>=30;
                lighting.azimuth=measuredFrames<30?35.f:110.f;
            }
            if(cascadeSelfTest&&measuredFrames==24)lighting.azimuth+=25;
            if(demandSelfTest)lighting.ray.shadows=measuredFrames<10||(measuredFrames>=20&&measuredFrames<30);
            const bool replacingSky=lighting.sky.enabled&&lighting.sky.replace_imported;
            if(replacingSky!=previousSkyReplacement){++casterRevision;previousSkyReplacement=replacingSky;updateCasterBounds();}
            ensureRayScene(casterRevision);
            if(lighting.wind.enabled&&!lighting.wind.paused)windTime+=std::min(step,.1f)*lighting.wind.speed;
            if(treeWind.Count()&&windQueries[frameSlot]) {frameCommandList->resetTimerQueryPool(windQueries[frameSlot].Get());frameCommandList->beginTimerQuery(windQueries[frameSlot].Get());}
            const bool windChanged=treeWind.Record(frameCommandList.Get(),lighting.wind,fixedWindTime>=0?fixedWindTime:windTime);
            if(windChanged) {++windDispatches;if(lighting.ray.ready)rayScene->RecordWindRebuild(frameCommandList.Get());}
            if(treeWind.Count()&&windQueries[frameSlot]) {frameCommandList->endTimerQuery(windQueries[frameSlot].Get());frameCommandList->resolveTimerQueryData(windQueries[frameSlot].Get());windSubmitted[frameSlot]=true;}
            const bool raySun=lighting.ray.ready&&lighting.ray.shadows;
            bool rasterReceiver=false;
            rasterReceiverBounds.clear();
            if(!lighting.ao_debug)for(std::size_t draw=0;draw<pbrDraws.size();++draw) {
                const auto& material=pbrDraws[draw];
                if(visibleRanges[draw].count&&!hiddenSky(draw)&&material.material[10]<.5f&&(!raySun||material.alpha_blend)) {
                    rasterReceiver=true;
                    const auto range=visibleRanges[draw];
                    if(raySun)for(unsigned i=0;i<range.count;++i)rasterReceiverBounds.push_back(boundsByInstance[visibleIds[range.first+i]]);
                }
            }
            const bool rasterFog=!lighting.ao_debug&&depthPrepassActive&&lighting.fog.enabled&&lighting.fog.count&&
                lighting.fog.sun_shadows&&lighting.fog.sun_gain>0&&lighting.fog.debug_view!=2&&
                !(lighting.ray.ready&&lighting.ray.volume_shadows);
            const bool atlasRequired=lighting.shadows&&(rasterReceiver||rasterFog||lighting.cascade_debug||shadowSelfTest||cascadeSelfTest||EnvironmentEnabled("ART_FORCE_SHADOW_ATLAS"));
            if(atlasRequired)++atlasRequiredFrames;else ++atlasSkippedFrames;
            auto lightConstants=BuildDirectionalConstants(sceneMinimum,sceneMaximum,lighting);
            PbrShadowPlan cascadePlan;
            const std::array<float,3> sun{lightConstants[12],lightConstants[13],lightConstants[14]};
            if(shadowPlanner&&atlasRequired) {
                auto fitted=shadowPlanner({cameraConstants,sun,sceneMinimum,sceneMaximum,lighting.shadow_distance,lighting.split_lambda,lighting.cascade_blend});
                if(!fitted){std::cerr<<"Cascade fitting failed: "<<fitted.GetError().message<<"\n";return false;}
                cascadePlan=fitted.Value();
                for(const auto& rows:cascadePlan.rows)for(float f:rows)if(!std::isfinite(f))return false;
                std::copy(cascadePlan.rows[0].begin(),cascadePlan.rows[0].end(),lightConstants.begin());
            }
            const bool restrictReceivers=raySun&&!rasterFog&&!lighting.cascade_debug&&!shadowSelfTest&&!cascadeSelfTest&&
                setting("ART_SHADOW_RECEIVER_CULL",1,0,1)>0;
            std::array<FrustumPlanes,4> receiverPlanes{};
            if(atlasRequired&&shadowPlanner)for(unsigned c=0;c<4;++c)
                receiverPlanes[c]=ReceiverCasterPlanes(cascadePlan.rows[c],restrictReceivers?std::span<const VisibilityBounds>(rasterReceiverBounds):std::span<const VisibilityBounds>{});
            const bool reuseShadow=!windChanged&&receiverPlanes==cachedReceiverPlanes&&atlasRequired&&shadowPlanner&&lighting.shadow_cache&&shadowCache.Reusable(cascadePlan,sun,casterRevision);
            if(casterMoved&&!reuseShadow&&shadowCache.Reusable(cascadePlan,sun,casterRevision-1))++casterOnlyInvalidations;
            bool atlasRendered=false;
            lighting.shadow_cache_hit=lighting.shadows&&reuseShadow;
            std::array<float,64> localConstants{};
            const std::array<float,16> baseLocalConstants{
                static_cast<float>(localLights.size()),lighting.local_points?1.f:0.f,lighting.local_spots?1.f:0.f,lighting.local_gain,
                float(pendingWidth),float(pendingHeight),cameraConstants[7],20.f,
                lighting.clustered?float(clusters.columns):0.f,float(clusters.rows),float(clusters.slices),float(clusters.capacity),
                lighting.ibl?std::exp2(lighting.environment_exposure):0.f,lighting.environment_rotation*0.01745329252f,
                hasEnvironment?float(environment.specular.size()-1):0.f,lighting.local_areas?1.f:0.f};
            std::copy(baseLocalConstants.begin(),baseLocalConstants.end(),localConstants.begin());
            if(shadowPlanner){for(unsigned c=1;c<4;++c)std::copy(cascadePlan.rows[c].begin(),cascadePlan.rows[c].end(),localConstants.begin()+16+(c-1)*12);
                std::copy(cascadePlan.splits.begin(),cascadePlan.splits.end(),localConstants.begin()+52);
                localConstants[56]=4;localConstants[57]=lighting.cascade_blend;localConstants[58]=lighting.cascade_debug?1.f:0.f;localConstants[59]=cameraConstants[7];}
            std::copy_n(lightConstants.begin()+16,4,localConstants.begin()+60);
            if(pbr) {
                std::array<float,64> sunData{};std::copy_n(lightConstants.begin(),16,sunData.begin());
                sunData[16]=lighting.ray.ready&&lighting.ray.shadows&&lighting.shadows?1.f:0.f;
                sunData[17]=lighting.ray.ready&&lighting.ray.reflections?1.f:0.f;sunData[18]=lighting.ray.reflection_gain;
                auto* sunMapped=sunConstantBuffers[frameSlot]->map(0,sizeof(sunData));if(!sunMapped)return false;
                std::memcpy(sunMapped,sunData.data(),sizeof(sunData));sunConstantBuffers[frameSlot]->unmap();
                // Upload memory is mapped only after this frame slot's fence.
                void* mapped=localConstantBuffers[frameSlot]->map(0,sizeof(localConstants));
                if(!mapped)return false;
                std::memcpy(mapped,localConstants.data(),sizeof(localConstants));
                localConstantBuffers[frameSlot]->unmap();
            }
            clusterSubmitted[frameSlot]=false;
            const auto assignClusters=[&]() {
                CpuTaskTimer taskTimer{cpuTaskMs[0]};
                if(!pbr||!lighting.clustered)return;
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Record cluster assignment");
                QHWI_GPU_ZONE_SCOPED(queue.Get(),frameCommandList.Get(),"Cluster assignment");
#endif
                if(clusterQueries[frameSlot]) {
                    frameCommandList->resetTimerQueryPool(clusterQueries[frameSlot].Get());
                    frameCommandList->beginTimerQuery(clusterQueries[frameSlot].Get());
                }
                frameCommandList->beginComputePass();
                frameCommandList->bindComputePipeline(clusterPipeline.Get());
                frameCommandList->bindComputeDescriptorSet(clusterSets[frameSlot].Get());
                frameCommandList->pushComputeConstants(clusterLayout.Get(),cameraConstants.data(),0);
                frameCommandList->dispatch(static_cast<std::uint32_t>((clusterCells+63)/64),1,1,64,1,1);
                frameCommandList->endComputePass();
                if(!graph)frameCommandList->setState(clusterBuffers[frameSlot].Get(),qhwi::BufferState_PixelShader_StorageRead);
                if(clusterQueries[frameSlot]) {
                    frameCommandList->endTimerQuery(clusterQueries[frameSlot].Get());
                    frameCommandList->resolveTimerQueryData(clusterQueries[frameSlot].Get());
                    clusterSubmitted[frameSlot]=true;
                }
            };
            if(pbr&&shadowPlanner&&atlasRequired&&!reuseShadow) {
                CpuTaskTimer taskTimer{cpuTaskMs[1]};
                shadowVisibleIds.clear();lighting.shadow_casters=lighting.shadow_batches=0;
                if(prepareDraws)for(std::size_t b=0;b<casterBatches.size();++b)
                    casterBatches[b].count=(!pbrDraws[b].alpha_blend&&pbrDraws[b].material[10]<.5f&&!hiddenSky(b))?visibilityBatches[b].count:0;
                for(unsigned c=0;c<4;++c) {
                    const auto& planes=receiverPlanes[c];
                    auto& ids=casterScratch;
                    SelectVisibleInstances(planes,prepareDraws?casterBatches:visibilityBatches,instanceBounds,lighting.caster_culling,instanceActive,ids,shadowRanges[c]);
                    const auto offset=static_cast<std::uint32_t>(shadowVisibleIds.size());
                    for(std::size_t b=0;b<shadowRanges[c].size();++b){auto& range=shadowRanges[c][b];range.first+=offset;
                        if(!pbrDraws[b].alpha_blend&&pbrDraws[b].material[10]<.5f&&!hiddenSky(b)){lighting.shadow_casters+=range.count;lighting.shadow_batches+=range.count>0;shadowPotential+=pbrDraws[b].instance_count;}}
                    shadowVisibleIds.insert(shadowVisibleIds.end(),ids.begin(),ids.end());
                }
                shadowSelected+=lighting.shadow_casters;
                if(!shadowVisibleIds.empty()){frameCommandList->beginTransferPass();frameCommandList->updateBuffer(shadowIdentityIds[frameSlot].Get(),0,shadowVisibleIds.data(),shadowVisibleIds.size()*4);frameCommandList->endTransferPass();frameCommandList->setState(shadowIdentityIds[frameSlot].Get(),qhwi::BufferState_VertexShader_StorageRead);}
            }
            const auto copyShadowSample=[&](){if(shadowSelfTest&&(measuredFrames==10||measuredFrames==35)) {
                const unsigned sample=measuredFrames==10?0:1;frameCommandList->beginTransferPass();frameCommandList->copyTextureToBuffer(shadowReadbacks[sample].Get(),shadowTexture.Get());frameCommandList->endTransferPass();shadowCopied[sample]=true;}};
            const auto renderShadow=[&]() {
                CpuTaskTimer taskTimer{cpuTaskMs[2]};
                if(!pbr||!atlasRequired) {shadowSubmitted[frameSlot]=false;lighting.shadow_casters=lighting.shadow_batches=0;return;}
                if(reuseShadow){++shadowHits;shadowSubmitted[frameSlot]=false;copyShadowSample();if(!graph)frameCommandList->setState(shadowTexture.Get(),qhwi::TextureState_PixelShader_Sample);return;}
                atlasRendered=true;++shadowUpdates;
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Record directional shadow");
                QHWI_GPU_ZONE_SCOPED(queue.Get(),frameCommandList.Get(),"Directional shadow");
#endif
                if(shadowQueries[frameSlot]) {
                    frameCommandList->resetTimerQueryPool(shadowQueries[frameSlot].Get());
                    frameCommandList->beginTimerQuery(shadowQueries[frameSlot].Get());
                }
                qhwi::DepthStencilAttachmentDescription depth;
                depth.setTexture(shadowTexture.Get()).setDepthLoadOp(qhwi::AttachmentLoadOp::eClear)
                    .setDepthStoreOp(qhwi::AttachmentStoreOp::eStore).setClearValue({.depth=1});
                const unsigned count=shadowPlanner?4:1;
                for(unsigned c=0;c<count;++c){
                    // QHWI's deferred encoder has a 4 MiB budget per render pass.
                    // End each tile pass before recording the next city-sized list.
                    depth.setDepthLoadOp(c==0?qhwi::AttachmentLoadOp::eClear:qhwi::AttachmentLoadOp::eLoad);
                    frameCommandList->beginRenderPass(0,nullptr,&depth);
                    frameCommandList->bindVertexBuffer(vertexBuffer.Get(),0,0,gpuStride);
                    frameCommandList->bindIndexBuffer(indexBuffer.Get());
                    const unsigned x=(c%2)*2048,y=(c/2)*2048;
                    frameCommandList->setViewport({.x=float(x),.y=float(y),.w=2048,.h=2048});
                    frameCommandList->setScissor({.x=x,.y=y,.w=2048,.h=2048});
                    auto active=lightConstants;if(shadowPlanner)std::copy(cascadePlan.rows[c].begin(),cascadePlan.rows[c].end(),active.begin());
                    frameCommandList->bindGraphicsPipeline(shadowPipeline.Get());
                    frameCommandList->pushGraphicsConstants(shadowLayout.Get(),active.data());
                    GraphicsBindings bindings(frameCommandList.Get(),prepareDraws,bindingStatistics);
                    for(std::size_t draw=0;draw<pbrDraws.size();++draw) {
                        const auto& material=pbrDraws[draw];if(material.alpha_blend||material.material[10]>.5f||hiddenSky(draw))continue;
                        const auto range=shadowPlanner?shadowRanges[c][draw]:VisibilityRange{material.first_instance,material.instance_count};
                        if(!range.count)continue;
                        bindings.Bind(material.double_sided?shadowPipeline.Get():shadowCulledPipeline.Get(),shadowMaterialSets[draw][frameSlot].Get());
                        auto constants=material.material;constants[9]=std::bit_cast<float>(range.first);
                        frameCommandList->pushGraphicsConstants(shadowLayout.Get(),constants.data(),1);
                        frameCommandList->drawIndexed(int(material.index_count),int(range.count),int(material.first_index),0,0);
                    }
                    frameCommandList->endRenderPass();
                }
                copyShadowSample();
                if(!graph)frameCommandList->setState(shadowTexture.Get(),qhwi::TextureState_PixelShader_Sample);
                if(shadowQueries[frameSlot]) {
                    frameCommandList->endTimerQuery(shadowQueries[frameSlot].Get());
                    frameCommandList->resolveTimerQueryData(shadowQueries[frameSlot].Get());
                    shadowSubmitted[frameSlot]=true;
                }
            };
            bool depthRecorded=false;
            const auto renderDepth=[&]() {
                CpuTaskTimer taskTimer{cpuTaskMs[3]};
            if(depthRecorded||!depthPrepassActive)return;
            depthRecorded=true;
            beginGpuTask(1);
            if(pbr) {
                // Keep each deferred render pass below QHWI's 4 MiB encoder budget.
                // Downtown West has thousands of material draws, so a single
                // prepass list can overflow the native command allocator.
                constexpr std::size_t drawsPerPass=256;
                qhwi::DepthStencilAttachmentDescription sharedDepth;
                sharedDepth.setTexture(depthTexture.Get()).setDepthStoreOp(qhwi::AttachmentStoreOp::eStore).setClearValue({.depth=1});
                bool firstPass=true;
                const auto depthDrawCount=prepareDraws?preparedDraws.Opaque().size():pbrDraws.size();
                for(std::size_t first=0;first<std::max(std::size_t(1),depthDrawCount);first+=drawsPerPass) {
                    const auto last=std::min(depthDrawCount,first+drawsPerPass);
                    sharedDepth.setDepthLoadOp(firstPass?qhwi::AttachmentLoadOp::eClear:qhwi::AttachmentLoadOp::eLoad);
                    qhwi::ColorAttachmentDescription unusedColor{.loadOp=firstPass?qhwi::AttachmentLoadOp::eClear:qhwi::AttachmentLoadOp::eLoad,.storeOp=qhwi::AttachmentStoreOp::eStore};
                    unusedColor.setTexture(linearDepth.Get()).setClearValue({.rgba={20,0,0,0}});
                    frameCommandList->beginRenderPass(1,&unusedColor,&sharedDepth);
                    frameCommandList->setViewport({.w=float(pendingWidth),.h=float(pendingHeight)});
                    frameCommandList->setScissor({.w=pendingWidth,.h=pendingHeight});
                    frameCommandList->bindVertexBuffer(vertexBuffer.Get(),0,0,gpuStride);frameCommandList->bindIndexBuffer(indexBuffer.Get());
                    frameCommandList->bindGraphicsPipeline(depthPipeline.Get());
                    frameCommandList->pushGraphicsConstants(depthLayout.Get(),cameraConstants.data());
                    GraphicsBindings bindings(frameCommandList.Get(),prepareDraws,bindingStatistics);
                    for(std::size_t item=first;item<last;++item) {
                        const auto draw=prepareDraws?preparedDraws.Opaque()[item]:item;
                        const auto& material=pbrDraws[draw];const auto& visible=visibleRanges[draw];
                        if(material.alpha_blend||!visible.count||hiddenSky(draw))continue;
                        bindings.Bind(material.double_sided?depthPipeline.Get():depthCulledPipeline.Get(),materialSets[draw][frameSlot].Get());
                        auto constants=material.material;constants[9]=std::bit_cast<float>(visible.first);constants[10]=-1.f;
                        frameCommandList->pushGraphicsConstants(depthLayout.Get(),constants.data(),1);
                        frameCommandList->drawIndexed(int(selectedLods[draw].count),int(visible.count),int(selectedLods[draw].first),0,0);
                    }
                    frameCommandList->endRenderPass();
                    firstPass=false;
                }
            }
            endGpuTask(1);
            };
            bool aoRecorded=false;
            const auto renderAo=[&]() {
                CpuTaskTimer taskTimer{cpuTaskMs[4]};
                if(!pbr||aoRecorded)return;
                aoRecorded=true;
                beginGpuTask(2);
                frameCommandList->setState(linearDepth.Get(),qhwi::TextureState_ComputeShader_Sample);
                frameCommandList->setState(aoTexture.Get(),qhwi::TextureState_ComputeShader_StorageWrite);
                const std::array<float,8> settings{float(pendingWidth),float(pendingHeight),lighting.ao_radius,lighting.ao_strength,
                    depthPrepassActive&&lighting.ambient_occlusion==AmbientOcclusionRequest::Ssao?1.f:0.f,lighting.ao_bias,20.f,0};
                frameCommandList->beginComputePass();
                frameCommandList->bindComputePipeline(aoPipeline.Get());
                frameCommandList->bindComputeDescriptorSet(aoSet.Get());
                frameCommandList->pushComputeConstants(aoLayout.Get(),settings.data());
                frameCommandList->dispatch((pendingWidth+7)/8,(pendingHeight+7)/8,1,8,8,1);
                frameCommandList->endComputePass();
                frameCommandList->setState(aoTexture.Get(),qhwi::TextureState_PixelShader_Sample);
                endGpuTask(2);
            };
            bool fogUploadFailed=false;
            const auto renderRayLighting=[&]() {
                CpuTaskTimer taskTimer{cpuTaskMs[5]};
                if(!pbr)return;
                const auto& rt=lighting.ray;
                if(rt.ready&&(rt.reflections||(rt.shadows&&lighting.shadows))) {
                    if(rayQueries[frameSlot]) {
                        frameCommandList->resetTimerQueryPool(rayQueries[frameSlot].Get());
                        frameCommandList->beginTimerQuery(rayQueries[frameSlot].Get());
                    }
                    std::array<float,64> data{};std::copy(cameraConstants.begin(),cameraConstants.end(),data.begin());
                    std::copy_n(lightConstants.begin()+12,4,data.begin()+16);
                    data[20]=float(pendingWidth);data[21]=float(pendingHeight);data[22]=rt.bias;data[23]=rt.distance;
                    data[24]=rt.shadows&&lighting.shadows?1.f:0.f;data[25]=rt.reflections?1.f:0.f;data[26]=float(rt.reflection_samples);data[27]=float(gpuStride);
                    data[28]=localConstants[12];data[29]=localConstants[13];data[30]=localConstants[14];data[31]=lighting.ambient;data[32]=lighting.shadows?1.f:0.f;
                    if(!rayScene->RecordLighting(frameCommandList.Get(),unsigned(frameSlot),data,pendingWidth,pendingHeight))fogUploadFailed=true;
                    if(rayQueries[frameSlot]) {
                        frameCommandList->endTimerQuery(rayQueries[frameSlot].Get());
                        frameCommandList->resolveTimerQueryData(rayQueries[frameSlot].Get());
                        raySubmitted[frameSlot]=true;
                    }
                } else {
                    raySubmitted[frameSlot]=false;
                    frameCommandList->setState(rayOutput.Get(),qhwi::TextureState_ComputeShader_StorageWrite);
                    frameCommandList->beginComputePass();frameCommandList->bindComputePipeline(rayClearPipeline.Get());
                    frameCommandList->bindComputeDescriptorSet(rayClearSet.Get());
                    const std::array<float,4> data{float(pendingWidth),float(pendingHeight),0,0};
                    frameCommandList->pushComputeConstants(rayClearLayout.Get(),data.data());frameCommandList->dispatch((pendingWidth+7)/8,(pendingHeight+7)/8,1,8,8,1);
                    frameCommandList->endComputePass();frameCommandList->setState(rayOutput.Get(),qhwi::TextureState_PixelShader_Sample);
                }
            };
            const auto renderScene=[&]() {

            if(!depthRecorded)renderDepth();
            renderAo();
            renderRayLighting();if(fogUploadFailed)return;
            if(occlusionEnabled)gpuVisibility.Record(frameCommandList.Get(),unsigned(frameSlot),cameraConstants,linearDepth.Get(),visibleIdBuffers[frameSlot].Get());
            CpuTaskTimer taskTimer{cpuTaskMs[6]};
            if(gpuQueries[frameSlot]) {
                frameCommandList->resetTimerQueryPool(gpuQueries[frameSlot].Get());
                frameCommandList->beginTimerQuery(gpuQueries[frameSlot].Get());
            }
            {
#ifdef ART_VIEWER_TRACY
            QHWI_GPU_ZONE_SCOPED(queue.Get(),frameCommandList.Get(),"PBR scene + Dear ImGui");
#endif
            qhwi::ColorAttachmentDescription frameAttachment{
                .loadOp = qhwi::AttachmentLoadOp::eClear,
                .storeOp = qhwi::AttachmentStoreOp::eStore};
            frameAttachment.setTexture(swapchain->getCurrentImage());
            frameAttachment.setClearValue({.rgba = {0.025f, 0.03f, 0.04f, 1.0f}});
            if(lighting.ao_debug)frameAttachment.setClearValue({.rgba={1,1,1,1}});
            qhwi::DepthStencilAttachmentDescription frameDepthAttachment;
            frameDepthAttachment.setTexture(depthTexture.Get()).setDepthLoadOp(pbr&&depthPrepassActive?qhwi::AttachmentLoadOp::eLoad:qhwi::AttachmentLoadOp::eClear)
                .setDepthStoreOp(qhwi::AttachmentStoreOp::eStore).setClearValue({.depth = 1.0f});
            frameCommandList->beginRenderPass(1, &frameAttachment, &frameDepthAttachment);
            frameCommandList->setViewport({.w = static_cast<float>(pendingWidth),
                                            .h = static_cast<float>(pendingHeight)});
            frameCommandList->setScissor({.w = pendingWidth, .h = pendingHeight});
            frameCommandList->bindVertexBuffer(vertexBuffer.Get(), 0, 0, gpuStride);
            frameCommandList->bindIndexBuffer(indexBuffer.Get());
            frameCommandList->bindGraphicsPipeline(pipeline.Get());
            if (fly) frameCommandList->pushGraphicsConstants(layout.Get(),cameraConstants.data());
            if (pbr) {
                if(!prepareDraws){
                for(std::size_t draw=0;draw<pbrDraws.size();++draw) {
                    const auto& center=drawCenters[draw];
                    drawDepths[draw]=(center[0]-cameraX)*sy*cp+(center[1]-cameraY)*sp-(center[2]-cameraZ)*cy*cp;
                }
                std::stable_sort(drawOrder.begin(),drawOrder.end(),[&](auto a,auto b) {
                    if(pbrDraws[a].alpha_blend!=pbrDraws[b].alpha_blend) return !pbrDraws[a].alpha_blend;
                    return pbrDraws[a].alpha_blend && drawDepths[a]>drawDepths[b];
                });
                }
                GraphicsBindings bindings(frameCommandList.Get(),prepareDraws,bindingStatistics);
                std::size_t recordedDraws=0;
                const auto& ordered=prepareDraws?preparedDraws.Ordered():drawOrder;
                for (const auto draw : ordered) {
                    const auto& material=pbrDraws[draw];
                    const auto& visible=visibleRanges[draw];
                    if(!visible.count||hiddenSky(draw))continue;
                    if(recordedDraws&&recordedDraws%128==0) {
                        bindings.Reset();
                        frameCommandList->endRenderPass();
                        frameAttachment.loadOp=qhwi::AttachmentLoadOp::eLoad;
                        frameDepthAttachment.setDepthLoadOp(qhwi::AttachmentLoadOp::eLoad);
                        frameCommandList->beginRenderPass(1,&frameAttachment,&frameDepthAttachment);
                        frameCommandList->setViewport({.w=float(pendingWidth),.h=float(pendingHeight)});
                        frameCommandList->setScissor({.w=pendingWidth,.h=pendingHeight});
                        frameCommandList->bindVertexBuffer(vertexBuffer.Get(),0,0,gpuStride);
                        frameCommandList->bindIndexBuffer(indexBuffer.Get());
                        frameCommandList->bindGraphicsPipeline(pipeline.Get());
                        frameCommandList->pushGraphicsConstants(layout.Get(),cameraConstants.data());
                    }
                    ++recordedDraws;
                    auto* selected=material.double_sided
                        ? (material.alpha_blend ? blendedPipeline.Get() : pipeline.Get())
                        : (material.alpha_blend ? culledBlendedPipeline.Get() : culledPipeline.Get());
                    bindings.Bind(selected,materialSets[draw][frameSlot].Get());
                    auto constants=material.material;constants[9]=std::bit_cast<float>(visible.first);
                    constants[11]=std::bit_cast<float>(selectedInstance);
                    if(lighting.ao_debug)constants[10]=2.f;
                    frameCommandList->pushGraphicsConstants(layout.Get(),constants.data(),1);
                    if(occlusionEnabled)frameCommandList->drawIndexedIndirect(gpuVisibility.Arguments(unsigned(frameSlot)),draw*20);
                    else frameCommandList->drawIndexed(int(selectedLods[draw].count),int(visible.count),int(selectedLods[draw].first),0,0);
                }
            } else frameCommandList->drawIndexed(static_cast<int>(indices.size()));
            frameCommandList->endRenderPass();
            beginGpuTask(3);
            // Native composition subpass of the renderer's scene pass. Linear
            // depth is a declared scene read; UI is drawn after the fog.
            frameAttachment.loadOp=qhwi::AttachmentLoadOp::eLoad;
            frameDepthAttachment.setDepthLoadOp(qhwi::AttachmentLoadOp::eLoad);
            if(pbr&&depthPrepassActive)frameCommandList->setState(linearDepth.Get(),qhwi::TextureState_PixelShader_Sample);
            frameCommandList->beginRenderPass(1,&frameAttachment,&frameDepthAttachment);
            if(pbr&&depthPrepassActive&&((lighting.fog.enabled&&lighting.fog.count)||lighting.sky.enabled||lighting.fog.debug_view>0)&&!lighting.ao_debug) {
                frameCommandList->setViewport({.w=float(pendingWidth),.h=float(pendingHeight)});
                frameCommandList->setScissor({.w=pendingWidth,.h=pendingHeight});
                const bool rayVolume=lighting.ray.ready&&lighting.ray.volume_shadows&&lighting.shadows&&lighting.fog.sun_shadows;
                const bool halfResolution=rayVolume&&halfFogEnabled&&lighting.fog.enabled&&lighting.fog.count>0&&lighting.fog.debug_view==0;
                if(halfResolution) {
                    frameCommandList->endRenderPass();
                    qhwi::ColorAttachmentDescription fogAttachment{.loadOp=qhwi::AttachmentLoadOp::eDontCare,.storeOp=qhwi::AttachmentStoreOp::eStore};
                    fogAttachment.setTexture(halfFog.Get());
                    frameCommandList->beginRenderPass(1,&fogAttachment,nullptr);
                    frameCommandList->setViewport({.w=float((pendingWidth+1)/2),.h=float((pendingHeight+1)/2)});
                    frameCommandList->setScissor({.w=(pendingWidth+1)/2,.h=(pendingHeight+1)/2});
                }
                if(rayVolume)rayScene->BindFog(frameCommandList.Get(),unsigned(frameSlot),halfResolution);
                else {frameCommandList->bindGraphicsPipeline(fogPipeline.Get());frameCommandList->bindGraphicsDescriptorSet(fogSets[frameSlot].Get());}
                std::array<float,20> constants{};
                std::copy(cameraConstants.begin(),cameraConstants.end(),constants.begin());
                constants[16]=float(pendingWidth);constants[17]=float(pendingHeight);constants[18]=lighting.fog.enabled?float(lighting.fog.count):0.f;constants[19]=halfResolution?2.f:0.f;
                std::array<float,132> volume{};
                static_assert(sizeof(volume)==528);
                for(unsigned i=0;i<lighting.fog.count;++i) {
                    const auto& box=lighting.fog.boxes[i];const unsigned offset=i*12;
                    for(unsigned a=0;a<3;++a){volume[offset+a]=box.position[a];volume[offset+4+a]=box.size[a]*.5f;volume[offset+8+a]=box.color[a];}
                    volume[offset+3]=box.density;volume[offset+7]=box.enabled?1.f:0.f;
                }
                std::copy_n(lightConstants.begin(),12,volume.begin()+36);
                if(shadowPlanner)for(unsigned c=1;c<4;++c)std::copy(cascadePlan.rows[c].begin(),cascadePlan.rows[c].end(),volume.begin()+36+c*12);
                std::copy(cascadePlan.splits.begin(),cascadePlan.splits.end(),volume.begin()+84);
                std::copy_n(lightConstants.begin()+12,4,volume.begin()+88);
                volume[92]=lighting.fog.sun_shadows&&lighting.shadows?1.f:0.f;volume[93]=lighting.bias;
                volume[94]=shadowPlanner?4.f:1.f;volume[95]=lighting.cascade_blend;
                volume[96]=lighting.fog.ambient;volume[97]=lighting.fog.sun_gain;volume[98]=lighting.fog.anisotropy;volume[99]=float(lighting.fog.steps);
                volume[100]=cameraConstants[7];
                volume[101]=lighting.fog.shadow_softness;volume[102]=float(lighting.fog.debug_view);
                volume[103]=float(gpuStride);
                const auto& sky=lighting.sky;
                volume[104]=sky.enabled?1.f:0.f;volume[105]=sky.exposure;volume[106]=sky.rayleigh;volume[107]=sky.mie;
                volume[108]=sky.clouds?1.f:0.f;volume[109]=sky.coverage;volume[110]=sky.density;volume[111]=sky.base_height*.001f;
                volume[112]=sky.thickness*.001f;volume[113]=sky.scale;
                volume[114]=std::cos(sky.wind_angle*.01745329252f);volume[115]=std::sin(sky.wind_angle*.01745329252f);
                volume[116]=float(sky.steps);volume[117]=sky.observer_height*.001f;volume[118]=sky.meters_per_unit*.001f;
                volume[119]=sky.fixed_time>=0?sky.fixed_time:std::chrono::duration<float>(now-measurementStart).count();
                volume[120]=sky.wind_speed*.001f;volume[121]=100;volume[122]=sky.cloud_shadows?1.f:0.f;volume[123]=sky.cloud_blue_noise?1.f:0.f;
                volume[128]=float(sky.model);volume[129]=sky.turbidity;
                volume[124]=rayVolume?1.f:0.f;volume[125]=lighting.ray.bias;volume[126]=lighting.ray.distance;volume[127]=float(lighting.ray.volume_stride);
                // Each upload slot is written only after its own frame fence.
                auto* mapped=fogConstants[frameSlot]->map(0,sizeof(volume));
                if(!mapped){fogUploadFailed=true;frameCommandList->endRenderPass();return;}
                std::memcpy(mapped,volume.data(),sizeof(volume));fogConstants[frameSlot]->unmap();
                frameCommandList->pushGraphicsConstants(rayVolume?rayScene->FogLayout():fogLayout.Get(),constants.data());
                frameCommandList->draw(3);
                if(halfResolution) {
                    frameCommandList->endRenderPass();
                    frameCommandList->setState(halfFog.Get(),qhwi::TextureState_PixelShader_Sample);
                    frameCommandList->beginRenderPass(1,&frameAttachment,&frameDepthAttachment);
                    frameCommandList->setViewport({.w=float(pendingWidth),.h=float(pendingHeight)});
                    frameCommandList->setScissor({.w=pendingWidth,.h=pendingHeight});
                    // Keep the procedural sky at display resolution; only the
                    // volumetric scattering/transmittance is reconstructed.
                    if(lighting.sky.enabled) {
                        frameCommandList->bindGraphicsPipeline(fogPipeline.Get());
                        frameCommandList->bindGraphicsDescriptorSet(fogSets[frameSlot].Get());
                        auto skyConstants=constants;skyConstants[18]=0;skyConstants[19]=0;
                        frameCommandList->pushGraphicsConstants(fogLayout.Get(),skyConstants.data());
                        frameCommandList->draw(3);
                    }
                    frameCommandList->bindGraphicsPipeline(fogReconstructPipeline.Get());
                    frameCommandList->bindGraphicsDescriptorSet(fogReconstructSet.Get());
                    const std::array<float,4> dimensions{float(pendingWidth),float(pendingHeight),float((pendingWidth+1)/2),float((pendingHeight+1)/2)};
                    frameCommandList->pushGraphicsConstants(fogReconstructLayout.Get(),dimensions.data());
                    frameCommandList->draw(3);
                }
            }
#ifdef ART_VIEWER_UI
            if(!hideOverlay)overlay.Render(frameCommandList.Get(),frameSlot);
#endif
            frameCommandList->endRenderPass();
            }
            endGpuTask(3);
            if(gpuQueries[frameSlot]) {
                frameCommandList->endTimerQuery(gpuQueries[frameSlot].Get());
                frameCommandList->resolveTimerQueryData(gpuQueries[frameSlot].Get());
                querySubmitted[frameSlot]=true;
            }
            };
            if(graph&&pbr) {
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Shared graph recording");
#endif
                BorrowedCommands recording(*frameCommandList.Get(),
                    {localLightBuffer.Get(),localConstantBuffers[frameSlot].Get(),clusterBuffers[frameSlot].Get()},
                    {swapchain->getCurrentImage(),depthTexture.Get(),shadowTexture.Get(),environmentTextures[0].Get(),environmentTextures[1].Get(),environmentTextures[2].Get(),linearDepth.Get(),aoTexture.Get()});
                const PbrFrameResources resources{recording.Buffer(0),recording.Buffer(1),recording.Buffer(2),
                    recording.Texture(0),recording.Texture(1),recording.Texture(2),{recording.Texture(3),recording.Texture(4),recording.Texture(5)},recording.Texture(6),recording.Texture(7)};
                const auto result=graph(recording,resources,[&](PbrFramePass pass)->Result<void> {
                    if(pass==PbrFramePass::ClusterAssignment)assignClusters();
                    else if(pass==PbrFramePass::DirectionalShadow)renderShadow();
                    else if(pass==PbrFramePass::DepthPrepass)renderDepth();
                    else if(pass==PbrFramePass::AmbientOcclusion)renderAo();
                    else if(pass==PbrFramePass::Scene)renderScene();
                    else return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Unknown frame pass"});
                    if(fogUploadFailed)return Result<void>::Failure(Error{ErrorCode::OutOfMemory,"Fog constant upload failed"});
                    return Result<void>::Success();
                });
                if(!result) {
                    std::cerr<<"Shared graph recording failed: "<<result.GetError().message<<"\n";
                    // This list may contain partial work. Never submit on failure.
                    queue->waitForIdle();DestroyWindow(window);return false;
                }
                ++graphFrames;
            } else {
                for(const auto pass:framePasses) {
                    if(pass==PbrFramePass::ClusterAssignment)assignClusters();
                    else if(pass==PbrFramePass::DirectionalShadow)renderShadow();
                    else if(pass==PbrFramePass::DepthPrepass)renderDepth();
                    else if(pass==PbrFramePass::AmbientOcclusion)renderAo();
                    else break;
                }
                renderScene();
                if(fogUploadFailed){queue->waitForIdle();DestroyWindow(window);return false;}
            }
            if(EnvironmentEnabled("ART_AO_SELF_TEST")&&(measuredFrames==5||measuredFrames==15||measuredFrames==25)) {
                const unsigned sample=unsigned((measuredFrames-5)/10);
                aoReadbackWidth[sample]=pendingWidth;aoReadbackHeight[sample]=pendingHeight;
                aoReadbackPitch[sample]=(pendingWidth*4+255)&~255u;
                aoReadbacks[sample]=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDownload)
                    .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(std::size_t(aoReadbackPitch[sample])*pendingHeight).setAutomaticBarriers(true));
                if(!aoReadbacks[sample])return false;
                frameCommandList->beginTransferPass();
                frameCommandList->copyTextureToBuffer(aoReadbacks[sample].Get(),aoTexture.Get());
                frameCommandList->endTransferPass();
                frameCommandList->setState(aoTexture.Get(),qhwi::TextureState_PixelShader_Sample);
            }
            if(EnvironmentEnabled("ART_DEPTH_READBACK_TEST")&&depthPrepassActive&&!depthReadback&&measuredFrames==5) {
                depthReadbackWidth=pendingWidth;depthReadbackHeight=pendingHeight;
                depthReadbackPitch=(pendingWidth*4+255)&~255u;
                depthReadback=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDownload)
                    .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(std::size_t(depthReadbackPitch)*pendingHeight).setAutomaticBarriers(true));
                if(!depthReadback)return false;
                frameCommandList->beginTransferPass();
                frameCommandList->copyTextureToBuffer(depthReadback.Get(),linearDepth.Get());
                frameCommandList->endTransferPass();
                // Leave the resource in the graph's declared final state so
                // both in-flight frame lists agree after this diagnostic copy.
                frameCommandList->setState(linearDepth.Get(),qhwi::TextureState_PixelShader_Sample);
            }
            if(capturePath&&!captureBuffer&&measuredFrames==5) {
                captureWidth=pendingWidth;captureHeight=pendingHeight;capturePitch=(captureWidth*4+255)&~255u;
                captureBuffer=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDownload)
                    .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(std::size_t(capturePitch)*captureHeight).setAutomaticBarriers(true));
                if(!captureBuffer)return false;
                frameCommandList->beginTransferPass();
                frameCommandList->copyTextureToBuffer(captureBuffer.Get(),swapchain->getCurrentImage());
                frameCommandList->endTransferPass();
            }
            frameCommandList->setState(swapchain->getCurrentImage(), qhwi::TextureState_Present);
            endGpuTask(0);
            frameCommandList->end();
            metrics.record_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-recordStart).count();
            cpuTaskMs[7]+=metrics.record_ms;
            qhwi::CommandList* frameCommands[] = {frameCommandList.Get()};
            queue->executeCommandLists(1, frameCommands, frameFences[frameSlot].Get(), swapchain.get());
            if(atlasRendered&&shadowPlanner){shadowCache.Submitted(cascadePlan,sun,casterRevision);cachedReceiverPlanes=receiverPlanes;}
            auto tracked=memorySession.backend.Submitted(frameSlot,frameFences[frameSlot].Get());
            if(!tracked){queue->waitForIdle();DestroyWindow(window);return false;}
            const auto presentStart=std::chrono::steady_clock::now();
            {
#ifdef ART_VIEWER_TRACY
                ZoneScopedN("Present");
#endif
                swapchain->presentImage(queue.Get());
            }
            metrics.present_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-presentStart).count();
#ifdef ART_VIEWER_TRACY
            TracyPlot("Local light count",double(localLights.size()));
            TracyPlot("Clustered lighting",lighting.clustered?1.0:0.0);
            TracyPlot("Local light gain",double(lighting.local_gain));
            TracyPlot("CPU culling ms",double(metrics.cull_ms));
            TracyPlot("Visible instances",double(metrics.visible_instances));
            TracyPlot("Visible batches",double(metrics.visible_batches));
            TracyPlot("Submitted scene triangles",double(metrics.submitted_triangles));
            TracyPlot("Frame ms",double(metrics.frame_ms));
            TracyPlot("CPU record ms",double(metrics.record_ms));
            TracyPlot("Fence wait ms",double(metrics.fence_ms));
            TracyPlot("Present CPU ms",double(metrics.present_ms));
            if(metrics.gpu_ready)TracyPlot("GPU render ms",double(metrics.gpu_ms));
            TracyPlot("GPU directional shadow ms",double(metrics.shadow_ms));
            TracyPlot("GPU cluster assignment ms",double(metrics.cluster_ms));
            TracyPlot("GPU scene and overlay ms",double(metrics.scene_ms));
            FrameMark;
#endif
            frameSlot=(frameSlot+1)%frameFences.size();
            ++measuredFrames; ++titleFrames;
            if(benchmarkFrames&&measuredFrames>=benchmarkFrames)running=false;
            if(resizeSelfTest && (measuredFrames==15 || measuredFrames==30)) {
                const auto target=resizeTargets[measuredFrames==15?0:1];
                const LONG testWidth=target[0],testHeight=target[1];
                RECT testBounds{0,0,testWidth,testHeight};
                AdjustWindowRectExForDpi(&testBounds,WS_OVERLAPPEDWINDOW,FALSE,0,GetDpiForWindow(window));
                SetWindowPos(window,nullptr,0,0,testBounds.right-testBounds.left,testBounds.bottom-testBounds.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
            if((resizeSelfTest||shadowSelfTest||cascadeSelfTest||demandSelfTest) && measuredFrames>=45)running=false;
            const auto titleNow=std::chrono::steady_clock::now();
            const float titleSeconds=std::chrono::duration<float>(titleNow-titleStart).count();
            if(titleSeconds>=0.5f) {
                wchar_t title[256];
                swprintf_s(title,L"artEngine | %ux%u | %.1f FPS | %.2f ms | RMB look | WASD fly | Shift boost | Wheel speed",
                    pendingWidth,pendingHeight,titleFrames/titleSeconds,1000.f*titleSeconds/titleFrames);
                SetWindowTextW(window,title);
                titleFrames=0;titleStart=titleNow;
            }
        }
    }
    sceneSettings.Flush();
    auto released=memorySession.Close();
    if(!released){std::cerr<<"Lighting memory release failed: "<<released.GetError().message<<"\n";DestroyWindow(window);return false;}
    queue->waitForIdle();
    if(EnvironmentEnabled("ART_AO_SELF_TEST")) {
        for(unsigned sample=0;sample<3;++sample) {
            if(!aoReadbacks[sample]){std::cerr<<"AO self-test did not reach all samples\n";return false;}
            const auto* bytes=static_cast<const std::byte*>(aoReadbacks[sample]->map(0,std::size_t(aoReadbackPitch[sample])*aoReadbackHeight[sample]));
            if(!bytes)return false;
            std::size_t invalid=0,dark=0;
            for(unsigned y=0;y<aoReadbackHeight[sample];++y)for(unsigned x=0;x<aoReadbackWidth[sample];++x) {
                float value;std::memcpy(&value,bytes+std::size_t(y)*aoReadbackPitch[sample]+x*4,4);
                if(!std::isfinite(value)||value<0||value>1)++invalid;
                if(value<.9999f)++dark;
            }
            aoReadbacks[sample]->unmap();
            std::cout<<"AO self-test sample "<<sample<<": invalid="<<invalid<<", occluded="<<dark<<"\n";
            if(invalid||(sample==1?!dark:dark)){std::cerr<<"AO Off/SSAO/Off output check failed\n";return false;}
        }
    }
    if(EnvironmentEnabled("ART_DEPTH_READBACK_TEST")) {
        if(!depthReadback){std::cerr<<"Linear depth test did not record a sample\n";return false;}
        const auto* bytes=static_cast<const std::byte*>(depthReadback->map(0,std::size_t(depthReadbackPitch)*depthReadbackHeight));
        if(!bytes)return false;
        std::size_t geometryPixels=0,invalidPixels=0;
        float nearest=20;
        for(unsigned y=0;y<depthReadbackHeight;++y)for(unsigned x=0;x<depthReadbackWidth;++x) {
            float value;std::memcpy(&value,bytes+std::size_t(y)*depthReadbackPitch+x*4,4);
            if(!std::isfinite(value)||value<=0||value>20.001f)++invalidPixels;
            else if(value<19.999f){++geometryPixels;nearest=std::min(nearest,value);}
        }
        depthReadback->unmap();
        std::cout<<"Linear depth readback: geometry="<<geometryPixels<<", invalid="<<invalidPixels<<", nearest="<<nearest<<"\n";
        if(!geometryPixels||invalidPixels)return false;
    }
    if(capturePath&&captureBuffer) {
        const auto* bytes=static_cast<const char*>(captureBuffer->map(0,std::size_t(capturePitch)*captureHeight));
        if(!bytes)return false;
        std::ofstream image(capturePath,std::ios::binary);
        image<<"P6\n"<<captureWidth<<" "<<captureHeight<<"\n255\n";
        for(unsigned y=0;y<captureHeight;++y)for(unsigned x=0;x<captureWidth;++x)image.write(bytes+y*capturePitch+x*4,3);
        captureBuffer->unmap();
        if(!image)return false;
        std::cout<<"Rendered frame saved: "<<capturePath<<"\n";
    }
    if(demandSelfTest) {
        if(!lighting.ray.ready||atlasRequiredFrames<20||atlasSkippedFrames<20||shadowUpdates<1){std::cerr<<"Cascade demand transition test failed\n";return false;}
        std::cout<<"Cascade demand transition test passed\n";
    }
    std::cout<<"Cascade demand: required="<<atlasRequiredFrames<<", skipped="<<atlasSkippedFrames<<"\n";
    std::cout<<"GPU task average: wind_and_as="<<windGpuSum/std::max(1u,windGpuCount)<<"ms samples="<<windGpuCount<<"\n";
    std::cout<<"Tree wind dispatches: "<<windDispatches<<"; phase="<<windTime<<"\n";
    if(shadowPlanner)std::cout<<"Cascade atlas: 4x2048, updates="<<shadowUpdates<<", cache hits="<<shadowHits<<", caster selections="<<shadowSelected<<"/"<<shadowPotential<<", moving revision="<<casterRevision<<", caster-only invalidations="<<casterOnlyInvalidations<<"\n";
    if(cascadeSelfTest&&(casterRevision!=2||shadowUpdates<(shadowSelfTest?3u:4u)||shadowHits<1||(instanceData.size()>1&&casterOnlyInvalidations!=1))){std::cerr<<"Cascade invalidation self-test failed\n";return false;}
    if(shadowSelfTest) {
        if(!shadowCopied[0]||!shadowCopied[1]) {std::cerr<<"Shadow test did not collect both maps\n";DestroyWindow(window);return false;}
        const auto* first=static_cast<const float*>(shadowReadbacks[0]->map(0,shadowReadbackBytes));
        const auto* second=static_cast<const float*>(shadowReadbacks[1]->map(0,shadowReadbackBytes));
        if(!first||!second)return false;
        std::size_t written=0,changed=0,invalid=0;
        for(std::size_t pixel=0;pixel<shadowReadbackBytes/4;++pixel) {
            if(first[pixel]<0.9999f)++written;
            if(std::abs(first[pixel]-second[pixel])>0.0001f)++changed;
            if(!std::isfinite(first[pixel])||!std::isfinite(second[pixel])||first[pixel]<0||first[pixel]>1||second[pixel]<0||second[pixel]>1)++invalid;
        }
        shadowReadbacks[0]->unmap();shadowReadbacks[1]->unmap();
        std::cout<<"Shadow GPU readback: covered="<<written<<", changed after sun rotation="<<changed<<", invalid="<<invalid<<"\n";
        if(written<100||changed<100||invalid) {DestroyWindow(window);return false;}
        std::cout<<"Shadow self-test passed (depth coverage, sun rotation, disable/re-enable)\n";
    }
    if(resizeSelfTest && (!verifiedResizes[0]||!verifiedResizes[1]||pendingWidth!=resizeTargets[1][0]||pendingHeight!=resizeTargets[1][1]||measuredFrames<45)) {
        std::cerr << "Viewer resize self-test did not reach expected final size/frame count\n";
        DestroyWindow(window); return false;
    }
    if(resizeSelfTest)std::cout << "Viewer resize self-test passed (two resizes with ImGui/Tracy): "<<resizeTargets[0][0]<<"x"<<resizeTargets[0][1]<<" -> "<<resizeTargets[1][0]<<"x"<<resizeTargets[1][1]<<"\n";
    std::cout<<"Final camera: "<<camera.position[0]<<","<<camera.position[1]<<","<<camera.position[2]<<","<<camera.yaw<<","<<camera.pitch<<" (angles in radians), locked="<<lockCamera<<"\n";
    std::cout<<"Shared graph executor: "<<graphFrames<<" recorded frames\n";
    std::cout<<"Clusters: "<<lighting.clustered<<", assignment="<<metrics.cluster_ms<<"ms, scene="<<metrics.scene_ms<<"ms, list bytes per slot="<<clusterBytes<<"\n";
    std::cout<<"Sky model: "<<(lighting.sky.model==1?"MLDSM neural":"single scattering")<<", enabled="<<lighting.sky.enabled<<", turbidity="<<lighting.sky.turbidity<<"\n";
    std::cout<<"Ray lighting: ready="<<lighting.ray.ready<<", shadows="<<lighting.ray.shadows<<", reflections="<<lighting.ray.reflections
        <<", volume="<<lighting.ray.volume_shadows<<", surface GPU="<<lighting.ray.lighting_ms<<"ms, volume stride="<<lighting.ray.volume_stride<<"\n";
    std::cout<<"Local lights: "<<localLights.size()<<", points="<<lighting.local_points<<", spots="<<lighting.local_spots<<", gain="<<lighting.local_gain<<", rectangles="<<lighting.area_count<<", areas="<<lighting.local_areas<<"\n";
    std::cout<<"Draw preparation: enabled="<<prepareDraws<<", average="<<preparationMs/std::max<std::uint64_t>(1,measuredFrames)
        <<"ms, bindings="<<bindingStatistics.issued<<"/"<<bindingStatistics.requested<<"\n";
    if(occlusionEnabled)gpuVisibility.Report();
    std::cout<<"Mesh LOD average saved triangles: "<<(lodFrames?lodSavedTriangles/lodFrames:0)<<"; occlusion="<<occlusionEnabled<<"\n";
    std::cout<<"Visibility: "<<metrics.visible_instances<<"/"<<maximumVisibleIds<<" instances, "
        <<metrics.visible_batches<<"/"<<pbrDraws.size()<<" batches, "<<metrics.submitted_triangles
        <<" scene triangles, culling="<<frustumCulling<<", CPU="<<metrics.cull_ms<<"ms\n";
    std::cout << "Performance metrics: record=" << metrics.record_ms << "ms, fence=" << metrics.fence_ms
        << "ms, present=" << metrics.present_ms << "ms, GPU=" << metrics.gpu_ms << "ms, shadow=" << metrics.shadow_ms << "ms, GPU timestamp valid=" << metrics.gpu_ready << "\n";
    const float measuredSeconds=std::chrono::duration<float>(std::chrono::steady_clock::now()-measurementStart).count();
    const char* gpuTaskNames[]{"whole_frame", "depth", "ao", "fog_sky_ui", "cluster", "shadow", "ray", "pbr"};
    for(unsigned i=0;i<8;++i)std::cout<<"GPU task average: "<<gpuTaskNames[i]<<"="<<taskGpuSum[i]/std::max(1u,taskGpuCount[i])<<"ms samples="<<taskGpuCount[i]<<"\n";
    const char* taskNames[]{"cluster", "caster_selection", "shadow_record", "depth_record", "ao_record", "ray_record", "pbr_fog_ui_record", "total_record"};
    for(unsigned i=0;i<cpuTaskMs.size();++i)
        std::cout<<"CPU task average: "<<taskNames[i]<<"="<<cpuTaskMs[i]/std::max<std::uint64_t>(1,measuredFrames)<<"ms\n";
    std::cout << "Frame throughput: " << measuredFrames << " frames / " << measuredSeconds << " seconds = " << measuredFrames/measuredSeconds << " FPS at " << pendingWidth << "x" << pendingHeight << "\n";
    DestroyWindow(window);
    return true;
}

bool RunIndexedGeometry(std::span<const float> positions,
                        std::span<const std::uint32_t> indices) noexcept {
    return RunGeometry(positions, indices, false);
}

bool RunIndexedLitGeometry(std::span<const float> vertices,
                           std::span<const std::uint32_t> indices) noexcept { return RunGeometry(vertices, indices, true); }
bool RunIndexedFlyGeometry(std::span<const float> vertices,
                           std::span<const std::uint32_t> indices) noexcept { return RunGeometry(vertices, indices, true, true); }

bool RunClearFrame() noexcept {
    constexpr float triangle[] = {0.0f, 0.70f, 0.0f, -0.65f, -0.55f, 0.0f, 0.65f, -0.55f, 0.0f};
    constexpr std::uint32_t indices[] = {0, 1, 2};
    return RunIndexedGeometry(triangle, indices);
}

bool RunPbrGeometry(std::span<const float> vertices, std::span<const std::uint32_t> indices,
                    std::span<const PbrDraw> draws, std::span<const PbrFramePass> passes,std::span<const PbrLocalLight> lights,PbrClusterGrid clusters,const PbrGraphRecorder& graph,const PbrResourceFactory& resourceFactory,const PbrEnvironment& environment,const PbrShadowPlanner& shadowPlanner,const PbrLtcTables& ltc) noexcept {
    if (vertices.empty() || vertices.size()%21 || draws.empty()) return false;
    for (const auto index : indices) if (index>=vertices.size()/21) return false;
    for (const auto& draw : draws) {
        if (!draw.index_count || draw.first_index>indices.size() || draw.index_count>indices.size()-draw.first_index) return false;
    }
    constexpr std::array defaultPasses{PbrFramePass::DirectionalShadow,PbrFramePass::Scene};
    if(passes.empty())passes=defaultPasses;
    const auto ordered=!passes.empty()&&passes[0]==PbrFramePass::ClusterAssignment?passes.subspan(1):passes;
    if(ordered.empty()||ordered[0]!=PbrFramePass::DirectionalShadow||ordered.back()!=PbrFramePass::Scene||
        !(ordered.size()==2||(ordered.size()==3&&ordered[1]==PbrFramePass::DepthPrepass)||(ordered.size()==4&&ordered[1]==PbrFramePass::DepthPrepass&&ordered[2]==PbrFramePass::AmbientOcclusion)))return false;
    auto prepared=std::vector<PbrDraw>(draws.begin(),draws.end());
    for(auto& draw:prepared) {
        const auto offset=std::size_t(indices[draw.first_index])*21;
        std::copy_n(vertices.begin()+offset+12,4,draw.material.begin());
        std::copy_n(vertices.begin()+offset+16,3,draw.material.begin()+4);
        draw.material[7]=vertices[offset+19];draw.material[8]=vertices[offset+20];
    }
    return RunGeometry(vertices,indices,true,true,prepared,passes,{},lights,clusters,graph,resourceFactory,environment,shadowPlanner,ltc);
}

bool RunInstancedPbrGeometry(std::span<const float> vertices,std::span<const std::uint32_t> indices,
    std::span<const PbrDraw> draws,std::span<const PbrInstance> instances,std::span<const PbrFramePass> passes,std::span<const PbrLocalLight> lights,PbrClusterGrid clusters,const PbrGraphRecorder& graph,const PbrResourceFactory& resourceFactory,const PbrEnvironment& environment,const PbrShadowPlanner& shadowPlanner,const PbrLtcTables& ltc) noexcept {
    if(vertices.empty()||vertices.size()%12||indices.empty()||draws.empty()||instances.empty())return false;
    if(vertices.size_bytes()>0xffffffffull){std::cerr<<"Scene vertex view exceeds 4 GiB; partitioning required\n";return false;}
    for(auto index:indices)if(index>=vertices.size()/12)return false;
    for(const auto& draw:draws)
        if(!draw.index_count||draw.first_index>indices.size()||draw.index_count>indices.size()-draw.first_index||
           !draw.instance_count||draw.first_instance>instances.size()||draw.instance_count>instances.size()-draw.first_instance)return false;
    const auto ordered=!passes.empty()&&passes[0]==PbrFramePass::ClusterAssignment?passes.subspan(1):passes;
    if(ordered.empty()||ordered[0]!=PbrFramePass::DirectionalShadow||ordered.back()!=PbrFramePass::Scene||
        !(ordered.size()==2||(ordered.size()==3&&ordered[1]==PbrFramePass::DepthPrepass)||(ordered.size()==4&&ordered[1]==PbrFramePass::DepthPrepass&&ordered[2]==PbrFramePass::AmbientOcclusion)))return false;
    return RunGeometry(vertices,indices,true,true,draws,passes,instances,lights,clusters,graph,resourceFactory,environment,shadowPlanner,ltc);
}

bool RunBufferRoundTrip() noexcept {
    qhwi::Context::Description contextDescription;
    contextDescription.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12);
    auto context = qhwi::createContext(contextDescription);
    if (!context) return false;
    auto device = context->createDevice({});
    if (!device) return false;
    auto queue = device->createCommandQueue();
    if (!queue) return false;

    constexpr std::size_t size = 64;
    std::array<std::byte, size> expected{};
    for (std::size_t i = 0; i < expected.size(); ++i) expected[i] = static_cast<std::byte>(i + 1);
    auto gpu = device->createBuffer(qhwi::BufferDesc().setName("roundtrip_gpu")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_ByteAddressBuffer)
        .setSize(size).setAutomaticBarriers(true));
    auto download = device->createBuffer(qhwi::BufferDesc().setName("roundtrip_download")
        .setHeapType(qhwi::HeapType::eDownload).setUsage(qhwi::BufferUsage_ByteAddressBuffer)
        .setSize(size).setAutomaticBarriers(true));
    if (!gpu || !download) return false;

    auto commandList = device->createCommandList(queue.Get(),
        {.name = "buffer_roundtrip", .supportsAutomaticBarriers = true});
    auto fence = device->createFence(qhwi::FenceState_Unsignaled, "buffer_roundtrip_fence");
    if (!commandList || !fence) return false;
    commandList->begin();
    commandList->beginTransferPass();
    const qhwi::CopyBufferRegion region{0, 0, size};
    commandList->updateBuffer(gpu.Get(), 0, expected.data(), size);
    commandList->copyBuffer(download.Get(), gpu.Get(), region);
    commandList->endTransferPass();
    commandList->end();
    qhwi::CommandList* commands[] = {commandList.Get()};
    queue->executeCommandLists(1, commands, fence.Get());
    if (fence->wait().code != qhwi::ResultCode::eSuccess) return false;
    void* mapped = download->map(0, size);
    if (!mapped) return false;
    const bool matches = std::memcmp(mapped, expected.data(), size) == 0;
    download->unmap();
    return matches;
}

bool RunFrameMemoryCheck() noexcept {
    auto context=qhwi::createContext(qhwi::Context::Description().setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12).setDebug(true));
    if(!context)return false;
    auto device=context->createDevice({});if(!device)return false;
    auto queue=device->createCommandQueue();if(!queue)return false;
    FrameResourceDevice backend(*device.Get());
    if(backend.CreateBuffer({257,rhi::BufferUsage::Uniform,rhi::MemoryType::Upload})||
       backend.CreateBuffer({64,rhi::BufferUsage::Storage,rhi::MemoryType::Readback})||
       backend.CompletedValue({999,0,1}))return false;
    auto storage=backend.CreateBuffer({64,rhi::BufferUsage::Storage,rhi::MemoryType::DeviceLocal});
    if(!storage)return false;
    auto native=backend.Resolve(storage.Value());
    auto readback=device->createBuffer(qhwi::BufferDesc().setSize(64).setHeapType(qhwi::HeapType::eDownload)
        .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setAutomaticBarriers(true));
    auto list=device->createCommandList(queue.Get(),{.supportsAutomaticBarriers=true});
    auto fence=device->createFence(qhwi::FenceState_Unsignaled,"resource_test");
    if(!native||!readback||!list||!fence)return false;
    std::array<std::byte,64> data;for(unsigned i=0;i<data.size();++i)data[i]=std::byte(i+1);
    list->begin();list->beginTransferPass();list->updateBuffer(native.Get(),0,data.data(),data.size());
    list->copyBuffer(readback.Get(),native.Get(),{0,0,data.size()});list->endTransferPass();list->end();
    qhwi::CommandList* raw[]={list.Get()};queue->executeCommandLists(1,raw,fence.Get());
    if(!backend.Submitted(0,fence.Get())){queue->waitForIdle();return false;}
    native=nullptr;
    if(!backend.DestroyBuffer(storage.Value())||backend.Resolve(storage.Value())||backend.DeferredBuffers()!=1) {queue->waitForIdle();return false;}
    auto replacement=backend.CreateBuffer({64,rhi::BufferUsage::Storage,rhi::MemoryType::DeviceLocal});
    if(!replacement||replacement.Value()==storage.Value()||backend.Resolve(storage.Value())){queue->waitForIdle();return false;}
    if(!backend.Drain()||backend.DeferredBuffers()!=0||backend.CompletedValue(backend.Queue()).Value()!=1)return false;
    const auto* mapped=readback->map(0,data.size());if(!mapped)return false;
    const bool matches=std::memcmp(mapped,data.data(),data.size())==0;readback->unmap();
    if(!backend.DestroyBuffer(replacement.Value())||backend.LiveBuffers()!=0)return false;
    std::cout<<"QHWI memory checks passed: alignment, unsupported usage, foreign timeline, stale generation, deferred native release, fence completion and GPU readback\n";
    return matches;
}

} // namespace art::qhwi_adapter
