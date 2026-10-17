#include <art/qhwi-adapter/QhwiAdapter.hpp>
int main() {
    if (!art::qhwi_adapter::RunBufferRoundTrip()) return 1;
    return art::qhwi_adapter::RunClearFrame() ? 0 : 1;
}
