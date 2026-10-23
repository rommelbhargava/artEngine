#pragma once

#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace art::neural_runtime {

enum class Provider { Auto, Cpu };

struct Tensor {
    std::vector<std::uint32_t> shape;
    std::vector<float> values;
};

struct InferenceResult {
    Tensor output;
    Provider provider{Provider::Cpu};
    double milliseconds{0.0};
};

class Runtime {
public:
    explicit Runtime(Provider requested = Provider::Auto)
        : provider_(requested == Provider::Auto ? Provider::Cpu : requested) {}

    [[nodiscard]] Provider provider() const noexcept { return provider_; }

    [[nodiscard]] InferenceResult run(Tensor input) const {
        const auto begin = std::chrono::steady_clock::now();
        for (float& value : input.values) {
            value = 1.0F / (1.0F + std::exp(-value));
        }
        const auto end = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration<double, std::milli>(end - begin).count();
        return InferenceResult{std::move(input), provider_, elapsed};
    }

private:
    Provider provider_;
};

} // namespace art::neural_runtime
