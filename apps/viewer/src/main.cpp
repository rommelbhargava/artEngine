#include <art/qhwi-adapter/QhwiAdapter.hpp>
int main() {
    return art::qhwi_adapter::RunDeviceProbe() ? 0 : 1;
}
