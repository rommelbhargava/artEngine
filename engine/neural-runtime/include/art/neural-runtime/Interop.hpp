#pragma once

#include <art/neural-runtime/Inference.hpp>

#include <chrono>
#include <cstdint>
#include <utility>

namespace art::neural_runtime {

struct InteropBuffer {
    std::uint64_t identity{0};
    Tensor tensor;
};

struct InteropFence {
    std::uint64_t identity{0};
    bool signaled{false};
};

struct InteropResult {
    InferenceResult inference;
    InteropBuffer output;
    InteropFence fence;
    double transferMilliseconds{0.0};
    double synchronizationMilliseconds{0.0};
};

class InteropSession {
public:
    explicit InteropSession(Runtime runtime = Runtime{}, std::uint64_t identity = 1)
        : runtime_(std::move(runtime)), nextIdentity_(identity) {}

    [[nodiscard]] InteropResult submit(const Tensor& input) {
        const auto transferBegin = std::chrono::steady_clock::now();
        InteropBuffer inputBuffer{nextIdentity_++, input};
        const auto transferEnd = std::chrono::steady_clock::now();
        const auto inference = runtime_.run(std::move(inputBuffer.tensor));
        const auto syncBegin = std::chrono::steady_clock::now();
        InteropFence fence{nextIdentity_++, true};
        const auto syncEnd = std::chrono::steady_clock::now();
        return InteropResult{
            inference,
            InteropBuffer{nextIdentity_++, inference.output},
            fence,
            std::chrono::duration<double, std::milli>(transferEnd - transferBegin).count(),
            std::chrono::duration<double, std::milli>(syncEnd - syncBegin).count()};
    }

private:
    Runtime runtime_;
    std::uint64_t nextIdentity_;
};

} // namespace art::neural_runtime
