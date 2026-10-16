#pragma once
#include <art/rhi/Types.hpp>
#include <art/rhi/Presentation.hpp>
#include <art/core/Result.hpp>

namespace art::rhi {
// Shared structural and advertised-capability checks; adapters additionally
// validate native combinations, alignment, memory budget, state and handle ownership.
[[nodiscard]] Result<void> ValidateBufferDesc(const BufferDesc& desc,const Capabilities& capabilities);
[[nodiscard]] Result<void> ValidateTextureDesc(const TextureDesc& desc,const Capabilities& capabilities);
[[nodiscard]] Result<void> ValidateBufferCopy(const BufferCopy& copy,
    const BufferDesc& source,const BufferDesc& destination);
} // namespace art::rhi
