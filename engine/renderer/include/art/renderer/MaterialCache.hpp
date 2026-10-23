#pragma once
#include <art/core/Result.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace art::renderer {
enum class AlphaMode : std::uint8_t { Opaque, Mask, Blend };
struct PbrMaterial {
    std::array<float,4> base_color{1,1,1,1};
    std::array<std::uint64_t,5> texture_ids{}; // base color, metallic/roughness, normal, occlusion, emissive
    std::array<float,3> emissive{};
    float metallic=1.f, roughness=1.f, normal_scale=1.f, occlusion_strength=1.f, alpha_cutoff=.5f;
    AlphaMode alpha_mode=AlphaMode::Opaque;
    bool double_sided=false, unlit=false;
};
inline Result<void> ValidateMaterial(const PbrMaterial& material) {
    auto finite=[](float value){return std::isfinite(value);};
    for(float value:material.base_color)if(!finite(value)||value<0||value>1)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"PBR base color must be finite and normalized"});
    for(float value:material.emissive)if(!finite(value)||value<0)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"PBR emissive must be finite and non-negative"});
    if(!finite(material.metallic)||material.metallic<0||material.metallic>1||!finite(material.roughness)||material.roughness<=0||material.roughness>1||
       !finite(material.normal_scale)||material.normal_scale<0||!finite(material.occlusion_strength)||material.occlusion_strength<0||material.occlusion_strength>1||
       !finite(material.alpha_cutoff)||material.alpha_cutoff<0||material.alpha_cutoff>1)
        return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"PBR scalar is outside its documented range"});
    return Result<void>::Success();
}
class MaterialCache {
public:
    [[nodiscard]] Result<bool> Update(std::uint32_t id,std::uint64_t source_revision,const PbrMaterial& material) {
        auto valid=ValidateMaterial(material);if(!valid)return Result<bool>::Failure(valid.GetError());
        if(id>=entries_.size())entries_.resize(std::size_t(id)+1);
        auto& entry=entries_[id];if(entry.valid&&entry.revision==source_revision)return Result<bool>::Success(false);
        entry.material=material;entry.revision=source_revision;entry.valid=true;++rebuilds_;return Result<bool>::Success(true);
    }
    [[nodiscard]] const PbrMaterial* Get(std::uint32_t id)const noexcept {return id<entries_.size()&&entries_[id].valid?&entries_[id].material:nullptr;}
    [[nodiscard]] std::uint64_t Revision(std::uint32_t id)const noexcept {return id<entries_.size()&&entries_[id].valid?entries_[id].revision:0;}
    [[nodiscard]] std::size_t RebuildCount()const noexcept{return rebuilds_;}
private:
    struct Entry { PbrMaterial material{};std::uint64_t revision=0;bool valid=false; };
    std::vector<Entry> entries_;
    std::size_t rebuilds_=0;
};
} // namespace art::renderer
