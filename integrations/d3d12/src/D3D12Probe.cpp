#include <art/d3d12-adapter/D3D12Probe.hpp>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <limits>
#include <array>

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

Result<void> ProbeBufferRoundTrip() {
    ComPtr<IDXGIFactory6> factory;
    if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory))))
        return Result<void>::Failure(Error(ErrorCode::Unsupported, "Cannot create DXGI factory"));
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT index = 0; !adapter; ++index) {
        ComPtr<IDXGIAdapter1> candidate;
        if (factory->EnumAdapterByGpuPreference(index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&candidate)) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 desc{}; candidate->GetDesc1(&desc);
        ComPtr<ID3D12Device> test;
        if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && SUCCEEDED(D3D12CreateDevice(candidate.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&test)))) adapter = candidate;
    }
    if (!adapter) return Result<void>::Failure(Error(ErrorCode::Unsupported, "No D3D12 hardware adapter is available"));
    ComPtr<ID3D12Device> device; if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)))) return Result<void>::Failure(Error(ErrorCode::Unsupported, "Cannot create D3D12 device"));
    D3D12_COMMAND_QUEUE_DESC q{}; q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> queue; if (FAILED(device->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)))) return Result<void>::Failure(Error(ErrorCode::Unsupported, "Cannot create D3D12 queue"));
    D3D12_HEAP_PROPERTIES upload{}; upload.Type=D3D12_HEAP_TYPE_UPLOAD;
    D3D12_HEAP_PROPERTIES def{}; def.Type=D3D12_HEAP_TYPE_DEFAULT;
    D3D12_HEAP_PROPERTIES readback{}; readback.Type=D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC desc{}; desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER; desc.Width=256; desc.Height=1; desc.DepthOrArraySize=1; desc.MipLevels=1; desc.SampleDesc.Count=1; desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> src, gpu, dst;
    if (FAILED(device->CreateCommittedResource(&upload,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&src))) ||
        FAILED(device->CreateCommittedResource(&def,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&gpu))) ||
        FAILED(device->CreateCommittedResource(&readback,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&dst)))) return Result<void>::Failure(Error(ErrorCode::OutOfMemory,"Cannot create D3D12 probe buffers"));
    std::array<std::byte, 16> payload{}; for (std::size_t i=0;i<payload.size();++i) payload[i]=static_cast<std::byte>(i+1);
    void* mapped=nullptr; src->Map(0,nullptr,&mapped); std::memcpy(mapped,payload.data(),payload.size()); src->Unmap(0,nullptr);
    ComPtr<ID3D12CommandAllocator> allocator; ComPtr<ID3D12GraphicsCommandList> list;
    if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator))) || FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&list)))) return Result<void>::Failure(Error(ErrorCode::Unsupported,"Cannot create D3D12 command list"));
    list->CopyBufferRegion(gpu.Get(),0,src.Get(),0,payload.size()); D3D12_RESOURCE_BARRIER barrier{}; barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; barrier.Transition={gpu.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COPY_SOURCE}; list->ResourceBarrier(1,&barrier); list->CopyBufferRegion(dst.Get(),0,gpu.Get(),0,payload.size()); list->Close(); ID3D12CommandList* lists[]={list.Get()}; queue->ExecuteCommandLists(1,lists);
    ComPtr<ID3D12Fence> fence; device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)); HANDLE event=CreateEvent(nullptr,FALSE,FALSE,nullptr); queue->Signal(fence.Get(),1); fence->SetEventOnCompletion(1,event); WaitForSingleObject(event,5000); CloseHandle(event);
    mapped=nullptr; dst->Map(0,nullptr,&mapped); const bool matches=std::memcmp(mapped,payload.data(),payload.size())==0; dst->Unmap(0,nullptr);
    return matches ? Result<void>::Success() : Result<void>::Failure(Error(ErrorCode::DeviceLost,"D3D12 copy payload mismatch"));
}
} // namespace art::d3d12
