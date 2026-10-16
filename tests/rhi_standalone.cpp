#include <art/rhi/Device.hpp>
#include <art/rhi/Validation.hpp>
#include <type_traits>
static_assert(std::is_abstract_v<art::rhi::IDevice>);
int main(){
    art::rhi::Capabilities capabilities;
    capabilities.max_buffer_bytes=1024;
    capabilities.buffer_usages=art::rhi::BufferUsage::CopySource;
    auto result=art::rhi::ValidateBufferDesc({64,art::rhi::BufferUsage::CopySource},capabilities);
    return result?0:1;
}
