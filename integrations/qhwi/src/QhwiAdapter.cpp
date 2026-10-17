#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi_d3d12.h>

namespace art::qhwi_adapter {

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

} // namespace art::qhwi_adapter
