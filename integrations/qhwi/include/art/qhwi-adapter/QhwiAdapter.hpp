#pragma once

namespace art::qhwi_adapter {

[[nodiscard]] bool RunDeviceProbe() noexcept;
[[nodiscard]] bool RunClearFrame() noexcept;
[[nodiscard]] bool RunBufferRoundTrip() noexcept;

} // namespace art::qhwi_adapter
