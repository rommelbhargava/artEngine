#pragma once
#include <cstddef>
namespace art::qhwi_adapter {
struct TreeWindControls {
    bool enabled=true,paused=false;
    float strength=.025f,speed=1.f,direction=0;
    std::size_t vertices=0;
};
}
