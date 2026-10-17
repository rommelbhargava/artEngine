#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi_d3d12.h>
#include <memory>
#include <array>
#include <cstring>
#include <fstream>
#include <vector>
#include <cstdlib>
#include <span>
#include <cmath>
#include <windows.h>

namespace art::qhwi_adapter {

namespace {
LRESULT CALLBACK ViewerWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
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
                 std::span<const std::uint32_t> indices, bool lit, bool fly = false) noexcept {
    const std::size_t floatsPerVertex = fly ? 10 : lit ? 6 : 3;
    if (positions.empty() || positions.size() % floatsPerVertex != 0 || indices.empty()) return false;
    const std::uint32_t gpuStride = sizeof(float) * (fly ? 11 : floatsPerVertex);
    qhwi::Context::Description contextDescription;
    contextDescription.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12);
    contextDescription.setDebug(true);
    auto context = qhwi::createContext(contextDescription);
    if (!context) return false;

    const wchar_t* className = L"artEngineQhwiViewer";
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = ViewerWindowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = className;
    RegisterClassW(&windowClass);
    HWND window = CreateWindowExW(0, className, L"artEngine — QHWI glTF preview",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 960, 540,
        nullptr, nullptr, windowClass.hInstance, nullptr);
    if (!window) return false;

    auto device = context->createDevice({});
    if (!device) return false;
    device->setWindowSurface(qhwi::ext::toWindowSurface(window, 960, 540));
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
    const auto vertexDxil = readShader(fly ? "material_vs.dxil" : lit ? "scene_vs.dxil" : "triangle_vs.dxil");
    const auto pixelDxil = readShader(fly ? "material_ps.dxil" : lit ? "scene_ps.dxil" : "triangle_ps.dxil");
    if (vertexDxil.empty() || pixelDxil.empty()) return false;
    auto vertexShader = device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"), vertexDxil.data(), vertexDxil.size());
    auto pixelShader = device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"), pixelDxil.data(), pixelDxil.size());
    auto layout = device->createPipelineLayout({});
    qhwi::VertexInputState inputState;
    inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "POSITION", .semanticIndex = 0, .binding = 0,
        .format = fly ? qhwi::Format::eRgba32Float : qhwi::Format::eRgb32Float, .offset = 0, .stride = gpuStride});
    if (lit) inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "NORMAL", .semanticIndex = 0, .binding = 0,
        .format = qhwi::Format::eRgb32Float, .offset = static_cast<std::uint32_t>(sizeof(float) * (fly ? 4 : 3)), .stride = gpuStride});
    if (fly) inputState.vertexInputAttributeDescriptions.push_back({.semanticName = "COLOR", .semanticIndex = 0, .binding = 0,
        .format = qhwi::Format::eRgba32Float, .offset = sizeof(float) * 7, .stride = gpuStride});
    auto pipeline = device->createGraphicsPipeline(qhwi::GraphicsPipelineDesc()
        .setLayout(layout).setVertexShader(vertexShader).setPixelShader(pixelShader)
        .setVertexInputState(inputState).setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList)
        .setRasterizerState({.cullMode = qhwi::CullMode::eNone})
        .setDepthStencilState({.enableDepthTest = true, .enableDepthWrite = true})
        // QHWI's D3D12 swapchain currently exposes UNORM render targets.
        .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm})
        .setDepthStencilFormat(qhwi::Format::eD32Float));
    if (!vertexShader || !pixelShader || !layout || !pipeline) return false;
    auto vertexBuffer = device->createBuffer(qhwi::BufferDesc().setName("gltf_positions")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_VertexBuffer).setSize(positions.size() / floatsPerVertex * gpuStride).setAutomaticBarriers(true));
    auto indexBuffer = device->createBuffer(qhwi::BufferDesc().setName("gltf_indices")
        .setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_IndexBuffer).setSize(indices.size_bytes()).setAutomaticBarriers(true));
    if (!vertexBuffer || !indexBuffer) return false;
    auto createDepthTexture = [&](UINT width, UINT height) {
        return device->createTexture(qhwi::TextureDesc()
            .setName("gltf_preview_depth").setWidth(width).setHeight(height)
            .setFormat(qhwi::Format::eD32Float)
            .setUsage(qhwi::TextureUsage_DepthStencilAttachment)
            .setAutomaticBarriers(true));
    };
    auto depthTexture = createDepthTexture(960, 540);
    if (!depthTexture) return false;
    auto upload = device->createCommandList(queue.Get(), {.name = "upload_gltf_geometry", .supportsAutomaticBarriers = true});
    if (!upload) return false;
    upload->begin(); upload->beginTransferPass();
    upload->updateBuffer(vertexBuffer.Get(), 0, positions.data(), positions.size_bytes());
    upload->updateBuffer(indexBuffer.Get(), 0, indices.data(), indices.size_bytes());
    upload->endTransferPass(); upload->end();
    qhwi::CommandList* uploads[] = {upload.Get()}; queue->executeCommandLists(1, uploads); queue->waitForIdle();

    auto swapchainDescription = qhwi::ext::SwapchainDesc()
        .setNumImages(2)
        .setName("artEngine_qhwi_swapchain")
        .setAutomaticBarriers(true)
        .setVsync(true);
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
    commandList->setViewport({.w = 960.0f, .h = 540.0f});
    commandList->setScissor({.w = 960, .h = 540});
    commandList->endRenderPass();
    commandList->setState(swapchain->getCurrentImage(), qhwi::TextureState_Present);
    commandList->end();
    qhwi::CommandList* submitted[] = {commandList.Get()};
    queue->executeCommandLists(1, submitted, nullptr, swapchain.get());
    swapchain->presentImage(queue.Get());
    queue->waitForIdle();

    const char* durationText = std::getenv("ART_VIEWER_DURATION_MS");
    const auto duration = durationText ? std::strtoul(durationText, nullptr, 10) : 3000UL;
    const ULONGLONG deadline = GetTickCount64() + duration;
    bool running = true;
    bool resized = false;
    UINT pendingWidth = 960;
    UINT pendingHeight = 540;
    float cameraX = 0.0f, cameraY = 0.1f, cameraZ = 2.4f, yaw = 0.0f, pitch = -0.08f;
    ULONGLONG previousTick = GetTickCount64();
    std::vector<float> flyVertices;
    while (running && GetTickCount64() < deadline) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) running = false;
            if (message.message == WM_SIZE && message.wParam != SIZE_MINIMIZED) {
                pendingWidth = LOWORD(message.lParam);
                pendingHeight = HIWORD(message.lParam);
                resized = pendingWidth > 0 && pendingHeight > 0;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (resized) {
            queue->waitForIdle();
            const auto surface = qhwi::ext::toWindowSurface(window,
                static_cast<int>(pendingWidth), static_cast<int>(pendingHeight));
            device->setWindowSurface(surface);
            swapchain->resize(surface);
            depthTexture = createDepthTexture(pendingWidth, pendingHeight);
            if (!depthTexture) {
                DestroyWindow(window);
                return false;
            }
            resized = false;
        }
        if (running) {
            const auto now = GetTickCount64(); const float step = std::min(0.05f, static_cast<float>(now - previousTick) / 1000.0f); previousTick = now;
            if (fly && GetForegroundWindow() == window) {
            if (GetAsyncKeyState('R') & 0x8000) { cameraX=0; cameraY=.1f; cameraZ=2.4f; yaw=0; pitch=-.08f; }
            if (GetAsyncKeyState(VK_LEFT) & 0x8000) yaw -= step; if (GetAsyncKeyState(VK_RIGHT) & 0x8000) yaw += step;
            if (GetAsyncKeyState(VK_UP) & 0x8000) pitch = std::min(.8f,pitch+step); if (GetAsyncKeyState(VK_DOWN) & 0x8000) pitch = std::max(-.8f,pitch-step);
            const float forwardX=std::sin(yaw), forwardZ=-std::cos(yaw), speed=1.2f*step;
            if (GetAsyncKeyState('W') & 0x8000) { cameraX+=forwardX*speed; cameraZ+=forwardZ*speed; }
            if (GetAsyncKeyState('S') & 0x8000) { cameraX-=forwardX*speed; cameraZ-=forwardZ*speed; }
            if (GetAsyncKeyState('A') & 0x8000) { cameraX-=std::cos(yaw)*speed; cameraZ-=std::sin(yaw)*speed; }
            if (GetAsyncKeyState('D') & 0x8000) { cameraX+=std::cos(yaw)*speed; cameraZ+=std::sin(yaw)*speed; }
            if (GetAsyncKeyState('Q') & 0x8000) cameraY-=speed; if (GetAsyncKeyState('E') & 0x8000) cameraY+=speed;
            }
            if (fly) {
                flyVertices.resize(positions.size() / floatsPerVertex * 11);
                const float cy = std::cos(yaw), sy = std::sin(yaw);
                const float cp = std::cos(pitch), sp = std::sin(pitch);
                constexpr float nearPlane = 0.005f, farPlane = 20.0f;
                const float zScale = farPlane / (farPlane - nearPlane);
                const float aspect = static_cast<float>(pendingWidth) / pendingHeight;
                for (std::size_t i = 0, out = 0; i < positions.size(); i += floatsPerVertex, out += 11) {
                    const float dx = positions[i] - cameraX;
                    const float dy = positions[i + 1] - cameraY;
                    const float dz = positions[i + 2] - cameraZ;
                    const float viewX = cy * dx + sy * dz;
                    const float viewY = -sy * sp * dx + cp * dy + cy * sp * dz;
                    const float depth = sy * cp * dx + sp * dy - cy * cp * dz;
                    // Preserve W: hardware clips against the near plane and performs
                    // perspective-correct interpolation after rasterization.
                    flyVertices[out] = viewX / (0.75f * aspect);
                    flyVertices[out + 1] = viewY / 0.75f;
                    flyVertices[out + 2] = zScale * (depth - nearPlane);
                    flyVertices[out + 3] = depth;
                    flyVertices[out + 4] = cy * positions[i + 3] + sy * positions[i + 5];
                    flyVertices[out + 5] = -sy * sp * positions[i + 3] + cp * positions[i + 4] + cy * sp * positions[i + 5];
                    flyVertices[out + 6] = sy * cp * positions[i + 3] + sp * positions[i + 4] - cy * cp * positions[i + 5];
                    for (std::size_t channel = 0; channel < 4; ++channel)
                        flyVertices[out + 7 + channel] = positions[i + 6 + channel];
                }
            }
            swapchain->acquireNextImage();
            auto frameCommandList = device->createCommandList(queue.Get(),
                {.name = "clear_frame_loop", .supportsAutomaticBarriers = true});
            if (!frameCommandList) {
                DestroyWindow(window);
                return false;
            }
            frameCommandList->begin();
            if (fly) { frameCommandList->beginTransferPass(); frameCommandList->updateBuffer(vertexBuffer.Get(), 0, flyVertices.data(), flyVertices.size() * sizeof(float)); frameCommandList->endTransferPass(); frameCommandList->setState(vertexBuffer.Get(), qhwi::BufferState_VertexInput); }
            qhwi::ColorAttachmentDescription frameAttachment{
                .loadOp = qhwi::AttachmentLoadOp::eClear,
                .storeOp = qhwi::AttachmentStoreOp::eStore};
            frameAttachment.setTexture(swapchain->getCurrentImage());
            const float phase = static_cast<float>(GetTickCount64() % 2000) / 2000.0f;
            frameAttachment.setClearValue({.rgba = {0.05f + phase * 0.15f, 0.15f, 0.35f, 1.0f}});
            qhwi::DepthStencilAttachmentDescription frameDepthAttachment;
            frameDepthAttachment.setTexture(depthTexture.Get()).setDepthLoadOp(qhwi::AttachmentLoadOp::eClear)
                .setDepthStoreOp(qhwi::AttachmentStoreOp::eDontCare).setClearValue({.depth = 1.0f});
            frameCommandList->beginRenderPass(1, &frameAttachment, &frameDepthAttachment);
            frameCommandList->setViewport({.w = static_cast<float>(pendingWidth),
                                            .h = static_cast<float>(pendingHeight)});
            frameCommandList->setScissor({.w = pendingWidth, .h = pendingHeight});
            frameCommandList->bindVertexBuffer(vertexBuffer.Get(), 0, 0, gpuStride);
            frameCommandList->bindIndexBuffer(indexBuffer.Get());
            frameCommandList->bindGraphicsPipeline(pipeline.Get());
            frameCommandList->drawIndexed(static_cast<int>(indices.size()));
            frameCommandList->endRenderPass();
            frameCommandList->setState(swapchain->getCurrentImage(), qhwi::TextureState_Present);
            frameCommandList->end();
            qhwi::CommandList* frameCommands[] = {frameCommandList.Get()};
            queue->executeCommandLists(1, frameCommands, nullptr, swapchain.get());
            swapchain->presentImage(queue.Get());
            queue->waitForIdle();
        }
        Sleep(10);
    }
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

} // namespace art::qhwi_adapter
