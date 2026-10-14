#pragma once

#include <cstdint>
#include <limits>

namespace art {
template <class T>
struct Handle {
    static constexpr std::uint32_t invalid_index =
        std::numeric_limits<std::uint32_t>::max();
    std::uint64_t domain = 0;
    std::uint32_t index = invalid_index;
    std::uint32_t generation = 0;

    // Shape validation only; an owning pool determines whether a handle is live.
    explicit operator bool() const noexcept {
        return domain != 0 && index != invalid_index && generation != 0;
    }
    friend bool operator==(const Handle&, const Handle&) = default;
};

namespace detail {
// Process-local, non-recycled identity. Zero means identity space is exhausted.
[[nodiscard]] std::uint64_t AllocateHandleDomain() noexcept;
}
} // namespace art
