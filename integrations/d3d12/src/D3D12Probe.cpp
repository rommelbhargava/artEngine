#include <art/d3d12-adapter/D3D12Probe.hpp>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <limits>

namespace art::d3d12 {
namespace {
using Microsoft::WRL::ComPtr;
Error Failure(const char* operation, HRESULT value) {
    return Error(ErrorCode::Unsupported, operation, {{"hresult", std::to_string(static_cast<std::uint32_t>(value))}});
}
std::string Name(const DXGI_ADAPTER_DESC3& description) {
    const int count = WideCharToMultiByte(CP_UTF8, 0, description.Description, -1,
        nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(count > 0 ? count : 0), '\0');
    if (count > 1) {
        (void)WideCharToMultiByte(CP_UTF8, 0, description.Description, -1,
            result.data(), count, nullptr, nullptr);
        result.pop_back();
    }
    return result;
}
}

Result<DeviceProbe> ProbeDevice() {
    ComPtr<IDXGIFactory6> factory;
    if (const auto result = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)); FAILED(result))
        return Result<DeviceProbe>::Failure(Failure("CreateDXGIFactory2 failed", result));

    ComPtr<IDXGIAdapter1> selected;
    DXGI_ADAPTER_DESC3 selected_desc{};
    std::uint64_t largest_memory = 0;
    for (UINT index = 0;; ++index) {
        ComPtr<IDXGIAdapter1> candidate;
        if (factory->EnumAdapterByGpuPreference(index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                IID_PPV_ARGS(&candidate)) == DXGI_ERROR_NOT_FOUND) break;
        ComPtr<IDXGIAdapter4> advanced;
        if (FAILED(candidate.As(&advanced))) continue;
        DXGI_ADAPTER_DESC3 description{};
        advanced->GetDesc3(&description);
        if ((description.Flags & DXGI_ADAPTER_FLAG3_SOFTWARE) != 0) continue;
        ComPtr<ID3D12Device> supported;
        if (FAILED(D3D12CreateDevice(candidate.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&supported)))) continue;
        if (!selected || description.DedicatedVideoMemory > largest_memory) {
            selected = candidate; selected_desc = description; largest_memory = description.DedicatedVideoMemory;
        }
    }
    if (!selected) return Result<DeviceProbe>::Failure(Error(ErrorCode::Unsupported, "No hardware D3D12 feature-level 12_0 adapter is available"));

    ComPtr<ID3D12Device> device;
    if (const auto result = D3D12CreateDevice(selected.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)); FAILED(result))
        return Result<DeviceProbe>::Failure(Failure("D3D12CreateDevice failed", result));
    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> queue;
    if (const auto result = device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue)); FAILED(result))
        return Result<DeviceProbe>::Failure(Failure("CreateCommandQueue failed", result));
    ComPtr<ID3D12Fence> fence;
    if (const auto result = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)); FAILED(result))
        return Result<DeviceProbe>::Failure(Failure("CreateFence failed", result));
    return Result<DeviceProbe>::Success({Name(selected_desc), selected_desc.VendorId, selected_desc.DeviceId,
        selected_desc.DedicatedVideoMemory, fence->GetCompletedValue()});
}
} // namespace art::d3d12
