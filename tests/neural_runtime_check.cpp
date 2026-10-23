#include <art/neural-runtime/Inference.hpp>

#include <cassert>
#include <cmath>

int main() {
    using namespace art::neural_runtime;
    Runtime runtime;
    assert(runtime.provider() == Provider::Cpu);
    const auto result = runtime.run(Tensor{{2}, {-1.0F, 1.0F}});
    assert(result.output.values.size() == 2);
    assert(result.output.values[0] > 0.26F && result.output.values[0] < 0.27F);
    assert(result.output.values[1] > 0.73F && result.output.values[1] < 0.74F);
    assert(std::isfinite(result.milliseconds));
    assert(result.milliseconds >= 0.0);
    return 0;
}
