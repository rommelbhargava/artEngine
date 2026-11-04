#pragma once
#include "DirectionalLighting.hpp"
#include "FlyCamera.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
namespace art::qhwi_adapter {
struct SceneSettingsStatus {
    std::string path,message="Settings disabled";
    bool enabled=false,dirty=false,failed=false,blocked=false,save_requested=false;
};
// Viewer presentation preferences only. No graphics types or GPU ownership.
class SceneSettingsSession {
public:
    SceneSettingsSession()=default;
    SceneSettingsSession(const SceneSettingsSession&)=delete;
    SceneSettingsSession& operator=(const SceneSettingsSession&)=delete;
    ~SceneSettingsSession();
    void Open(const std::filesystem::path& scene,const std::filesystem::path& overrideFile,
        LightingControls& lighting,bool& culling,FlyCamera& camera);
    void Tick(const LightingControls& lighting,bool culling,const FlyCamera& camera,std::uint64_t nowMs);
    void AdoptRuntimeOverrides(const LightingControls& lighting,bool culling,const FlyCamera& camera);
    bool Flush();
    bool Loaded()const noexcept{return loaded_;}
    SceneSettingsStatus& Status()noexcept{return status_;}
private:
    bool Save();
    std::filesystem::path source_,file_;
    std::string pending_;
    LightingControls snapshot_;
    FlyCamera camera_;
    bool culling_=true;
    std::uint64_t hash_=0,lastAttempt_=0;
    std::filesystem::file_time_type stamp_{};
    bool loaded_=false,expectedExists_=false;
    SceneSettingsStatus status_;
};
}
