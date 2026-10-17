#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi_d3d12.h>
#include <memory>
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

bool RunClearFrame() noexcept {
    qhwi::Context::Description contextDescription;
    contextDescription.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12);
    auto context = qhwi::createContext(contextDescription);
    if (!context) return false;

    const wchar_t* className = L"artEngineQhwiViewer";
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = ViewerWindowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = className;
    RegisterClassW(&windowClass);
    HWND window = CreateWindowExW(0, className, L"artEngine — QHWI clear frame",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 960, 540,
        nullptr, nullptr, windowClass.hInstance, nullptr);
    if (!window) return false;

    auto device = context->createDevice({});
    if (!device) return false;
    device->setWindowSurface(qhwi::ext::toWindowSurface(window, 960, 540));
    auto queue = device->createCommandQueue();
    if (!queue) return false;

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
    commandList->beginRenderPass(1, &attachment, nullptr);
    commandList->setViewport({.w = 960.0f, .h = 540.0f});
    commandList->setScissor({.w = 960, .h = 540});
    commandList->endRenderPass();
    commandList->setState(swapchain->getCurrentImage(), qhwi::TextureState_Present);
    commandList->end();
    qhwi::CommandList* submitted[] = {commandList.Get()};
    queue->executeCommandLists(1, submitted, nullptr, swapchain.get());
    swapchain->presentImage(queue.Get());
    queue->waitForIdle();

    const ULONGLONG deadline = GetTickCount64() + 3000;
    bool running = true;
    while (running && GetTickCount64() < deadline) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) running = false;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    }
    DestroyWindow(window);
    return true;
}

} // namespace art::qhwi_adapter
