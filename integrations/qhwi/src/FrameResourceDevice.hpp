#pragma once
#include <art/core/HandlePool.hpp>
#include <art/rhi/Validation.hpp>
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi.h>
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
namespace art::qhwi_adapter {
// Resource-only bridge. Completion advances exclusively after an observed success
// from the actual QHWI submission fence, never elapsed time or frame count.
class FrameResourceDevice final:public rhi::IResourceDevice {
    struct BufferRecord {qre::RefCountPtr<qhwi::Buffer> native;rhi::BufferDesc description;};
    struct Pending {qre::RefCountPtr<qhwi::Fence> fence;std::uint64_t serial=0;};
    struct Deferred {qre::RefCountPtr<qhwi::Buffer> native;std::uint64_t serial;};
public:
    explicit FrameResourceDevice(qhwi::Device& device):device_(device),queueDomain_(detail::AllocateHandleDomain()) {
        capabilities_.max_buffer_bytes=64ull*1024*1024;
        capabilities_.buffer_usages=rhi::BufferUsage::Storage|rhi::BufferUsage::Uniform;
        capabilities_.upload_memory=true;
    }
    const rhi::Capabilities& GetCapabilities()const noexcept override{return capabilities_;}
    Result<rhi::BufferHandle> CreateBuffer(const rhi::BufferDesc& desc)override {
        auto valid=rhi::ValidateBufferDesc(desc,capabilities_);
        if(!valid)return Result<rhi::BufferHandle>::Failure(valid.GetError());
        const bool storage=desc.memory==rhi::MemoryType::DeviceLocal&&desc.usage==rhi::BufferUsage::Storage&&desc.size_bytes%4==0;
        const bool constant=desc.memory==rhi::MemoryType::Upload&&desc.usage==rhi::BufferUsage::Uniform&&desc.size_bytes%256==0;
        if(!storage&&!constant)return Result<rhi::BufferHandle>::Failure(Error{ErrorCode::Unsupported,"Frame resources support aligned device storage and upload uniform buffers"});
        auto native=device_.createBuffer(qhwi::BufferDesc().setName(storage?"owned_cluster_lists":"owned_lighting_constants")
            .setHeapType(storage?qhwi::HeapType::eDefault:qhwi::HeapType::eUpload)
            .setUsage(storage?(qhwi::BufferUsage_StructuredBuffer|qhwi::BufferUsage_StorageBuffer):qhwi::BufferUsage_ConstantBuffer)
            .setSize(desc.size_bytes).setAutomaticBarriers(true));
        if(!native)return Result<rhi::BufferHandle>::Failure(Error{ErrorCode::OutOfMemory,"QHWI buffer allocation failed"});
        auto added=buffers_.Emplace(BufferRecord{native,desc});
        if(!added)return Result<rhi::BufferHandle>::Failure(added.GetError());
        const auto h=added.Value();return Result<rhi::BufferHandle>::Success({h.domain,h.index,h.generation});
    }
    Result<rhi::TextureHandle> CreateTexture(const rhi::TextureDesc&)override {
        return Result<rhi::TextureHandle>::Failure(Error{ErrorCode::Unsupported,"Frame resource texture allocation is not implemented"});
    }
    Result<void> DestroyTexture(rhi::TextureHandle)override {
        return Result<void>::Failure(Error{ErrorCode::Unsupported,"Frame resource device owns buffers only"});
    }
    Result<void> DestroyBuffer(rhi::BufferHandle handle)override {
        const Handle<BufferRecord> h{handle.domain,handle.index,handle.generation};
        auto record=buffers_.Get(h);if(!record)return Result<void>::Failure(record.GetError());
        if(lastSubmitted_>completed_)deferred_.push_back({record.Value()->native,lastSubmitted_});
        return buffers_.Erase(h);
    }
    Result<std::uint64_t> CompletedValue(rhi::QueueHandle queue)override {
        if(queue!=Queue())return Result<std::uint64_t>::Failure(Error{ErrorCode::NotFound,"Foreign frame resource timeline"});
        return Result<std::uint64_t>::Success(completed_);
    }
    qre::RefCountPtr<qhwi::Buffer> Resolve(rhi::BufferHandle h)const {
        auto record=buffers_.Get({h.domain,h.index,h.generation});return record?record.Value()->native:nullptr;
    }
    qre::RefCountPtr<qhwi::Buffer> Resolve(rhi::BufferHandle h,const rhi::BufferDesc& expected)const {
        auto record=buffers_.Get({h.domain,h.index,h.generation});if(!record)return nullptr;
        const auto& actual=record.Value()->description;
        if(actual.size_bytes!=expected.size_bytes||actual.usage!=expected.usage||actual.memory!=expected.memory)return nullptr;
        return record.Value()->native;
    }
    rhi::QueueHandle Queue()const noexcept{return {queueDomain_,0,1};}
    rhi::FencePoint LastSubmission()const noexcept{return lastSubmitted_?rhi::FencePoint{Queue(),lastSubmitted_}:rhi::FencePoint{};}
    Result<void> Submitted(std::size_t slot,qhwi::Fence* fence) {
        if(slot>=pending_.size()||!fence||pending_[slot].fence||lastSubmitted_==std::numeric_limits<std::uint64_t>::max())
            return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Invalid or still-pending frame submission slot"});
        pending_[slot]={fence,++lastSubmitted_};return Result<void>::Success();
    }
    void SlotWaitSucceeded(std::size_t slot) {
        completed_=std::max(completed_,pending_[slot].serial);pending_[slot]={};Reclaim();
    }
    Result<void> Drain() {
        for(std::size_t slot=0;slot<pending_.size();++slot)if(pending_[slot].fence) {
            if(pending_[slot].fence->wait().code!=qhwi::ResultCode::eSuccess)
                return Result<void>::Failure(Error{ErrorCode::DeviceLost,"QHWI frame fence wait failed; retirement not collected"});
            SlotWaitSucceeded(slot);
        }
        return Result<void>::Success();
    }
    std::size_t DeferredBuffers()const noexcept{return deferred_.size();}
    std::size_t LiveBuffers()const noexcept{return buffers_.Size();}
private:
    void Reclaim(){std::erase_if(deferred_,[&](const auto& d){return d.serial<=completed_;});}
    qhwi::Device& device_;
    rhi::Capabilities capabilities_;
    HandlePool<BufferRecord> buffers_;
    std::array<Pending,2> pending_;
    std::vector<Deferred> deferred_;
    std::uint64_t queueDomain_,lastSubmitted_=0,completed_=0;
};
class LightingMemorySession {
public:
    explicit LightingMemorySession(qhwi::Device& device):backend(device){}
    ~LightingMemorySession(){if(!closed_){auto done=Close();if(!done)std::cerr<<"Lighting memory cleanup failed: "<<done.GetError().message<<"\n";}}
    Result<void> Initialize(const PbrResourceFactory& factory) {
        if(!factory)return Result<void>::Success();
        auto value=factory(backend);
        if(!value) {
            std::cout<<"Shared lighting allocation failure cleanup: native handles="<<backend.LiveBuffers()<<"\n";
            auto error=value.GetError();
            if(backend.LiveBuffers())error.context.push_back({"cleanup","Resource factory left live native handles"});
            return Result<void>::Failure(std::move(error));
        }
        owner=std::move(value).Value();
        if(!owner)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Null lighting resource owner"});
        const auto s=owner->Statistics();
        std::cout<<"Shared lighting memory allocated: "<<s.live_allocations<<" buffers, "<<s.live_bytes<<" bytes\n";
        return Result<void>::Success();
    }
    Result<void> Close() {
        if(closed_)return Result<void>::Success();
        if(owner) {
            auto retire=backend.LastSubmission()?owner->Retire(backend.LastSubmission()):owner->Cancel();
            if(!retire)return retire;
            auto collect=owner->Collect();if(!collect)return collect;
            const auto s=owner->Statistics();
            std::cout<<"Shared lighting memory before fence drain: live="<<s.live_bytes<<", pending="<<s.pending_bytes<<"\n";
        }
        auto waited=backend.Drain();if(!waited)return waited;
        if(owner) {
            auto collect=owner->Collect();if(!collect)return collect;
            const auto s=owner->Statistics();
            if(s.live_bytes||s.pending_bytes||backend.LiveBuffers())return Result<void>::Failure(Error{ErrorCode::DependencyFailed,"Lighting resources were not fully released"});
            std::cout<<"Shared lighting memory released: live=0, pending=0, native handles=0\n";
        }
        closed_=true;return Result<void>::Success();
    }
    FrameResourceDevice backend;
    std::unique_ptr<IPbrResourceOwner> owner;
private:bool closed_=false;
};
}
