#include <art/d3d12-adapter/D3D12Probe.hpp>
int main() {
    return art::d3d12::RunClearFrameViewer() ? 0 : 1;
}
