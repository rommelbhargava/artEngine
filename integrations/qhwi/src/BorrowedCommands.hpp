#pragma once
#include <art/rhi/Device.hpp>
#include <qhwi/qhwi.h>
#include <array>
namespace art::qhwi_adapter {
// A short-lived view over the caller-owned frame command list and resources.
// Domains are unique per view: handles from another frame cannot resolve here.
class BorrowedCommands final:public rhi::ICommandList {
public:
    BorrowedCommands(qhwi::CommandList& commands,std::array<qhwi::Buffer*,3> buffers,
        std::array<qhwi::Texture*,8> textures):commands_(commands),buffers_(buffers),textures_(textures),domain_(detail::AllocateHandleDomain()) {}
    rhi::BufferHandle Buffer(unsigned index)const {return index<buffers_.size()&&buffers_[index]?rhi::BufferHandle{domain_,index,1}:rhi::BufferHandle{};}
    rhi::TextureHandle Texture(unsigned index)const {return index<textures_.size()&&textures_[index]?rhi::TextureHandle{domain_,index,1}:rhi::TextureHandle{};}
    rhi::QueueHandle Queue()const noexcept override {return {domain_,0,1};}
    rhi::CommandState State()const noexcept override {return rhi::CommandState::Recording;}
    Result<void> Begin()override {return Unsupported();}
    Result<void> End()override {return Unsupported();}
    Result<void> Reset()override {return Unsupported();}
    Result<void> CopyBuffer(const rhi::BufferCopy&)override {return Unsupported();}
    Result<void> Barrier(const rhi::BufferBarrier& barrier)override {
        const auto h=barrier.buffer;
        if(h.domain!=domain_||h.generation!=1||h.index>=buffers_.size()||!buffers_[h.index])return Invalid();
        qhwi::BufferState state;
        switch(barrier.after) {
        case rhi::ResourceState::ShaderRead:
            state={qhwi::PipelineStage_ComputeShader|qhwi::PipelineStage_VertexOrPixelShader,qhwi::AccessMode_StorageRead};break;
        case rhi::ResourceState::ShaderWrite:state=qhwi::BufferState_ComputeShader_StorageWrite;break;
        case rhi::ResourceState::Uniform:
            state={qhwi::PipelineStage_ComputeShader|qhwi::PipelineStage_VertexOrPixelShader,qhwi::AccessMode_ConstantBufferRead};break;
        case rhi::ResourceState::CopySource:state=qhwi::BufferState_Transfer_Src;break;
        case rhi::ResourceState::CopyDestination:state=qhwi::BufferState_Transfer_Dst;break;
        case rhi::ResourceState::Vertex:state=qhwi::BufferState_VertexInput;break;
        case rhi::ResourceState::Index:state=qhwi::BufferState_IndexInput;break;
        default:return Unsupported();
        }
        // QHWI derives native before-states from its persistent resource tracker.
        commands_.setState(buffers_[h.index],state);
        if(barrier.before==rhi::ResourceState::ShaderWrite&&barrier.after==barrier.before)
            commands_.addGlobalBarrier({.srcStages=qhwi::PipelineStage_ComputeShader,.srcAccess=qhwi::AccessMode_StorageWrite,
                .dstStages=qhwi::PipelineStage_ComputeShader,.dstAccess=qhwi::AccessMode_StorageReadWrite});
        return Result<void>::Success();
    }
    Result<void> Barrier(const rhi::TextureBarrier& barrier)override {
        const auto h=barrier.texture;
        if(h.domain!=domain_||h.generation!=1||h.index>=textures_.size()||!textures_[h.index])return Invalid();
        qhwi::TextureState state;
        switch(barrier.after) {
        case rhi::ResourceState::ShaderRead:state={qhwi::PipelineStage_ComputeShader|qhwi::PipelineStage_PixelShader,qhwi::AccessMode_ShaderSampledRead,qhwi::ImageLayout::eShaderReadOnlyOptimal};break;
        case rhi::ResourceState::ShaderWrite:state=qhwi::TextureState_ComputeShader_StorageWrite;break;
        case rhi::ResourceState::DepthAttachment:state=qhwi::TextureState_DepthStencilAttachment;break;
        case rhi::ResourceState::ColorAttachment:state=qhwi::TextureState_ColorAttachment;break;
        case rhi::ResourceState::CopySource:state=qhwi::TextureState_Transfer_Src;break;
        case rhi::ResourceState::CopyDestination:state=qhwi::TextureState_Transfer_Dst;break;
        case rhi::ResourceState::Present:state=qhwi::TextureState_Present;break;
        default:return Unsupported();
        }
        commands_.setState(textures_[h.index],state);return Result<void>::Success();
    }
private:
    static Result<void> Unsupported(){return Result<void>::Failure(Error{ErrorCode::Unsupported,"Operation unsupported by borrowed frame recording view"});}
    static Result<void> Invalid(){return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Stale, foreign or invalid borrowed resource handle"});}
    qhwi::CommandList& commands_;
    std::array<qhwi::Buffer*,3> buffers_;
    std::array<qhwi::Texture*,8> textures_;
    std::uint64_t domain_;
};
}
