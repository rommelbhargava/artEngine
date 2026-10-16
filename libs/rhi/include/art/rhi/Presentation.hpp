#pragma once

#include <art/core/Result.hpp>
#include <art/rhi/Types.hpp>
#include <cstdint>

namespace art::rhi {
struct PresentationDesc { std::uint32_t width=0, height=0, buffer_count=2; Format format=Format::RGBA8Unorm; };
// Composition-root-owned present target. Native windows and swapchains stay private to adapters.
class IPresentationSurface {
public:
    virtual ~IPresentationSurface()=default;
    [[nodiscard]] virtual PresentationDesc Description() const noexcept=0;
    [[nodiscard]] virtual Result<void> Resize(std::uint32_t width,std::uint32_t height)=0;
    [[nodiscard]] virtual Result<void> Clear(float red,float green,float blue,float alpha)=0;
    [[nodiscard]] virtual Result<void> Present()=0;
};
[[nodiscard]] Result<void> ValidatePresentationDesc(const PresentationDesc& description);
} // namespace art::rhi
