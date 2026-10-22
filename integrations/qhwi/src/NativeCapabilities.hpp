#pragma once
#include <art/qhwi-adapter/Capabilities.hpp>
#include <qhwi/qhwi.h>
namespace art::qhwi_adapter {
BackendCapabilities ReadNativeCapabilities(qhwi::Device& device,bool graphicsQueue);
void ProbeNativeCapabilities(qhwi::Device& device,qhwi::CommandQueue& queue,BackendCapabilities& capabilities);
}
