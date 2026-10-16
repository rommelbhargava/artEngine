#pragma once

#include <art/core/Result.hpp>

#include <cstdint>
#include <string>

namespace art::d3d12 {
// Readable evidence from a successfully created native D3D12 device. No COM,
// DXGI, D3D12 or window-system type crosses this adapter boundary.
struct DeviceProbe {
    std::string adapter_name;
    std::uint32_t vendor_id = 0;
    std::uint32_t device_id = 0;
    std::uint64_t dedicated_video_memory = 0;
    std::uint64_t fence_initial_value = 0;
};

// Synchronous and externally serialized. Selects the highest-memory hardware
// adapter, creates a D3D12 device, direct command queue and fence, then tears
// them down before returning. It does not create a presentation surface.
[[nodiscard]] Result<DeviceProbe> ProbeDevice();

// Creates upload, device-local and readback buffers; copies a fixed payload
// through the graphics queue and waits for its fence before comparing bytes.
[[nodiscard]] Result<void> ProbeBufferRoundTrip();

// Opens a native window and continuously clears/presents a swapchain until it
// is closed. Native window and D3D12 types remain private to this adapter.
[[nodiscard]] Result<void> RunClearFrameViewer();
} // namespace art::d3d12
