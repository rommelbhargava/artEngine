#include <art/rhi/Validation.hpp>

namespace art::rhi {
namespace {
template<class T> constexpr std::uint32_t Bits(T value) {return static_cast<std::uint32_t>(value);}
Result<void> Invalid(const char* message) {
    return Result<void>::Failure(Error(ErrorCode::InvalidArgument,message));
}
Result<void> Unsupported(const char* message) {
    return Result<void>::Failure(Error(ErrorCode::Unsupported,message));
}
bool Known(Format format) {
    switch(format){
    case Format::RGBA8Unorm:case Format::RGBA8Srgb:case Format::BGRA8Unorm:
    case Format::R32Float:case Format::Depth32Float:return true;
    }
    return false;
}
}
Result<void> ValidateBufferDesc(const BufferDesc& desc,const Capabilities& caps) {
    if(!desc.size_bytes||!Bits(desc.usage)||(Bits(desc.usage)&~63u))
        return Invalid("Buffer requires nonzero size and known usage bits");
    switch(desc.memory){
    case MemoryType::DeviceLocal:case MemoryType::Upload:case MemoryType::Readback:break;
    default:return Invalid("Unknown buffer memory type");
    }
    if(desc.size_bytes>caps.max_buffer_bytes || (Bits(desc.usage)&~Bits(caps.buffer_usages)))
        return Unsupported("Buffer size or usage exceeds advertised capabilities");
    if((desc.memory==MemoryType::Upload&&!caps.upload_memory)||
       (desc.memory==MemoryType::Readback&&!caps.readback_memory))
        return Unsupported("Requested host memory is unavailable");
    return Result<void>::Success();
}
Result<void> ValidateTextureDesc(const TextureDesc& desc,const Capabilities& caps) {
    if(!desc.width||!desc.height||!desc.mip_levels||!Known(desc.format)||
       !Bits(desc.usage)||(Bits(desc.usage)&~63u))
        return Invalid("Texture requires dimensions, known format and usage");
    std::uint32_t dimension=desc.width>desc.height?desc.width:desc.height, levels=1;
    while(dimension>1){dimension>>=1;++levels;}
    if(desc.mip_levels>levels)return Invalid("Mip count exceeds the texture dimensions");
    const bool depth=desc.format==Format::Depth32Float;
    if((depth&&(Bits(desc.usage)&Bits(TextureUsage::ColorAttachment)))||
       (!depth&&(Bits(desc.usage)&Bits(TextureUsage::DepthAttachment))))
        return Invalid("Attachment usage does not match the format");
    if(desc.width>caps.max_texture_dimension_2d||desc.height>caps.max_texture_dimension_2d||
       desc.mip_levels>caps.max_texture_mip_levels)
        return Unsupported("Texture dimensions exceed advertised capabilities");
    for(const auto& format:caps.formats)
        if(format.format==desc.format && !(Bits(desc.usage)&~Bits(format.usages)))
            return Result<void>::Success();
    return Unsupported("Texture format/usage combination is unavailable");
}
Result<void> ValidateBufferCopy(const BufferCopy& copy,const BufferDesc& source,const BufferDesc& destination) {
    if(!copy.source||!copy.destination||!copy.size_bytes)
        return Invalid("Copy requires resource identities and nonzero size");
    if(!(Bits(source.usage)&Bits(BufferUsage::CopySource))||
       !(Bits(destination.usage)&Bits(BufferUsage::CopyDestination)))
        return Invalid("Copy resources lack required usage");
    // Subtraction avoids overflow even for adversarial 64-bit offsets/sizes.
    if(copy.source_offset>source.size_bytes||copy.size_bytes>source.size_bytes-copy.source_offset||
       copy.destination_offset>destination.size_bytes||copy.size_bytes>destination.size_bytes-copy.destination_offset)
        return Invalid("Copy range exceeds a buffer");
    if(copy.source==copy.destination) {
        const auto a=copy.source_offset,b=copy.destination_offset;
        if((a<=b&&b-a<copy.size_bytes)||(b<a&&a-b<copy.size_bytes))
            return Invalid("Overlapping copies within one buffer are invalid");
    }
    return Result<void>::Success();
}
Result<void> ValidatePresentationDesc(const PresentationDesc& desc) {
    if(!desc.width||!desc.height||desc.buffer_count<2||desc.buffer_count>4)
        return Invalid("Presentation requires nonzero dimensions and two to four buffers");
    if(desc.format!=Format::RGBA8Unorm&&desc.format!=Format::BGRA8Unorm&&desc.format!=Format::RGBA8Srgb)
        return Invalid("Presentation format must be a supported color format");
    return Result<void>::Success();
}
} // namespace art::rhi
