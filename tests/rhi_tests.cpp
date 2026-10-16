#include <art/rhi/Device.hpp>
#include <art/rhi/Validation.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <type_traits>
using namespace art;
using namespace art::rhi;
static_assert(!std::is_convertible_v<BufferHandle,TextureHandle>);
static_assert(std::is_abstract_v<IDevice>);
static_assert(std::is_abstract_v<ICommandList>);
namespace {
Capabilities Caps(){
    Capabilities result;
    result.max_buffer_bytes=4096;
    result.buffer_usages=BufferUsage::CopySource|BufferUsage::CopyDestination;
    result.max_texture_dimension_2d=1024;result.max_texture_mip_levels=11;
    result.formats={{Format::RGBA8Unorm,TextureUsage::CopyDestination|TextureUsage::Sampled}};
    return result;
}
// Compile-time adapter seam and deterministic error transport only, not a GPU emulator.
struct UnavailableDevice final:IDevice {
    Capabilities caps;
    bool lost=false;
    template<class T> Result<T> Failure(){
        return Result<T>::Failure(Error(lost?ErrorCode::DeviceLost:ErrorCode::Unsupported,
            lost?"Device lost":"No backend",{{"operation","test adapter"}}));
    }
    const Capabilities& GetCapabilities()const noexcept override{return caps;}
    Result<QueueHandle> GetQueue(QueueType)override{return Failure<QueueHandle>();}
    Result<BufferHandle> CreateBuffer(const BufferDesc&)override{return Failure<BufferHandle>();}
    Result<TextureHandle> CreateTexture(const TextureDesc&)override{return Failure<TextureHandle>();}
    Result<void> DestroyBuffer(BufferHandle)override{return Failure<void>();}
    Result<void> DestroyTexture(TextureHandle)override{return Failure<void>();}
    Result<void> WriteBuffer(BufferHandle,std::uint64_t,std::span<const std::byte>)override{return Failure<void>();}
    Result<void> ReadBuffer(BufferHandle,std::uint64_t,std::span<std::byte>)override{return Failure<void>();}
    Result<std::unique_ptr<ICommandList>> CreateCommandList(QueueHandle)override{return Failure<std::unique_ptr<ICommandList>>();}
    Result<FencePoint> Submit(QueueHandle,std::span<ICommandList* const>,std::span<const FencePoint>)override{return Failure<FencePoint>();}
    Result<std::uint64_t> CompletedValue(QueueHandle)override{return Failure<std::uint64_t>();}
    Result<bool> Wait(FencePoint,std::chrono::milliseconds)override{return Failure<bool>();}
    Result<void> WaitIdle()override{return Failure<void>();}
};
}
TEST_CASE("RHI buffer validation separates invalid and unsupported requests","[rhi]"){
    auto caps=Caps();BufferDesc desc{64,BufferUsage::CopySource,MemoryType::DeviceLocal};
    REQUIRE(ValidateBufferDesc(desc,caps));
    SECTION("empty size"){desc.size_bytes=0;REQUIRE(ValidateBufferDesc(desc,caps).GetError().code==ErrorCode::InvalidArgument);}
    SECTION("unknown usage"){desc.usage=static_cast<BufferUsage>(128);REQUIRE(ValidateBufferDesc(desc,caps).GetError().code==ErrorCode::InvalidArgument);}
    SECTION("unknown memory"){desc.memory=static_cast<MemoryType>(99);REQUIRE(ValidateBufferDesc(desc,caps).GetError().code==ErrorCode::InvalidArgument);}
    SECTION("unsupported limit"){desc.size_bytes=4097;REQUIRE(ValidateBufferDesc(desc,caps).GetError().code==ErrorCode::Unsupported);}
    SECTION("host memory"){desc.memory=MemoryType::Upload;REQUIRE_FALSE(ValidateBufferDesc(desc,caps));caps.upload_memory=true;REQUIRE(ValidateBufferDesc(desc,caps));}
    SECTION("unsupported usage"){desc.usage=BufferUsage::Storage;REQUIRE(ValidateBufferDesc(desc,caps).GetError().code==ErrorCode::Unsupported);}
}
TEST_CASE("RHI texture validation checks mips formats and usage combinations","[rhi]"){
    auto caps=Caps();TextureDesc desc{64,32,7,Format::RGBA8Unorm,TextureUsage::Sampled};
    REQUIRE(ValidateTextureDesc(desc,caps));
    SECTION("too many mips"){desc.mip_levels=8;REQUIRE(ValidateTextureDesc(desc,caps).GetError().code==ErrorCode::InvalidArgument);}
    SECTION("unsupported format"){desc.format=Format::BGRA8Unorm;REQUIRE(ValidateTextureDesc(desc,caps).GetError().code==ErrorCode::Unsupported);}
    SECTION("wrong attachment"){desc.usage=TextureUsage::DepthAttachment;REQUIRE(ValidateTextureDesc(desc,caps).GetError().code==ErrorCode::InvalidArgument);}
    SECTION("oversized"){desc.width=2048;REQUIRE(ValidateTextureDesc(desc,caps).GetError().code==ErrorCode::Unsupported);}
    SECTION("zero defaults"){REQUIRE_FALSE(ValidateTextureDesc({},caps));REQUIRE_FALSE(ValidateTextureDesc(desc,{}));}
}
TEST_CASE("RHI buffer copies reject overflowing ranges and overlap","[rhi]"){
    BufferDesc source{64,BufferUsage::CopySource|BufferUsage::CopyDestination};
    BufferCopy copy{{1,0,1},{1,1,1},0,0,64};
    REQUIRE(ValidateBufferCopy(copy,source,source));
    SECTION("overflow"){copy.source_offset=std::numeric_limits<std::uint64_t>::max();REQUIRE_FALSE(ValidateBufferCopy(copy,source,source));}
    SECTION("oversized"){copy.size_bytes=std::numeric_limits<std::uint64_t>::max();REQUIRE_FALSE(ValidateBufferCopy(copy,source,source));}
    SECTION("missing handle"){copy.source={};REQUIRE_FALSE(ValidateBufferCopy(copy,source,source));}
    SECTION("overlap"){copy.destination=copy.source;copy.size_bytes=32;copy.destination_offset=16;REQUIRE_FALSE(ValidateBufferCopy(copy,source,source));copy.destination_offset=32;REQUIRE(ValidateBufferCopy(copy,source,source));}
    SECTION("missing usage"){source.usage=BufferUsage::Storage;REQUIRE_FALSE(ValidateBufferCopy(copy,source,source));}
}
TEST_CASE("Backend neutral device API preserves unsupported and device lost errors","[rhi]"){
    UnavailableDevice adapter;IDevice& device=adapter;
    REQUIRE(device.CreateBuffer({}).GetError().code==ErrorCode::Unsupported);
    REQUIRE(device.GetQueue(QueueType::Transfer).GetError().code==ErrorCode::Unsupported);
    adapter.lost=true;
    REQUIRE(device.Submit({},{}).GetError().code==ErrorCode::DeviceLost);
    REQUIRE(device.Wait({},std::chrono::milliseconds{0}).GetError().code==ErrorCode::DeviceLost);
    REQUIRE(device.WaitIdle().GetError().context[0].value=="test adapter");
}
