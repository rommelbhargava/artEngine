#include <art/core/Handle.hpp>
#include <atomic>
#include <limits>

namespace art::detail {
std::uint64_t AllocateHandleDomain() noexcept {
    static std::atomic<std::uint64_t> next{1};
    auto current = next.load(std::memory_order_relaxed);
    while (current != 0) {
        const auto following = current == std::numeric_limits<std::uint64_t>::max()
            ? 0 : current + 1;
        if (next.compare_exchange_weak(current, following,
                std::memory_order_relaxed, std::memory_order_relaxed))
            return current;
    }
    return 0;
}
} // namespace art::detail
