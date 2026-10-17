#include <art/qhwi-adapter/QhwiAdapter.hpp>
int main() {
    return art::qhwi_adapter::RunClearFrame() ? 0 : 1;
}
