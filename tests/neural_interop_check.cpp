#include <art/neural-runtime/Interop.hpp>

#include <cassert>

int main() {
    using namespace art::neural_runtime;
    Runtime fallback(Provider::Hardware, Capabilities{false});
    assert(fallback.provider() == Provider::Cpu);
    InteropSession session(fallback);
    const auto result = session.submit(Tensor{{1}, {0.0F}});
    assert(result.inference.provider == Provider::Cpu);
    assert(result.output.identity != 0);
    assert(result.fence.signaled);
    assert(result.transferMilliseconds >= 0.0);
    assert(result.synchronizationMilliseconds >= 0.0);
    return 0;
}
