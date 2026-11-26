#include "SceneSettings.hpp"
#include <qre/thirdparty/nlohmann/json.hpp>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bit>
#include <fstream>
#include <iostream>
#include <type_traits>
#include <span>
#include <stdexcept>
namespace art::qhwi_adapter {
namespace {
using Json=nlohmann::json;
std::string Utf8(const std::filesystem::path& path) {
    const auto value=path.u8string();return {reinterpret_cast<const char*>(value.data()),value.size()};
}
template<class L,class F> void Fields(L& l,bool& culling,F&& f) {
#define V(g,n,x,lo,hi) f(g,n,x,double(lo),double(hi))
    V("sun","azimuth",l.azimuth,-180,180);V("sun","elevation",l.elevation,5,90);
    V("sun","animation",l.sun_animation,0,1);V("sun","day_seconds",l.sun_day_seconds,30,600);V("sun","phase",l.sun_phase,0,6.28318530718);
    V("sun","intensity",l.intensity,0,10);V("sun","ambient",l.ambient,0,.4);
    V("sun","shadows",l.shadows,0,1);V("sun","bias",l.bias,.00005,.005);
    V("sun","distance",l.shadow_distance,.02,20);V("sun","split_lambda",l.split_lambda,0,1);
    V("sun","blend",l.cascade_blend,0,.3);V("sun","cache",l.shadow_cache,0,1);
    V("sun","caster_culling",l.caster_culling,0,1);V("sun","debug",l.cascade_debug,0,1);
    V("lights","points",l.local_points,0,1);V("lights","spots",l.local_spots,0,1);
    V("lights","areas",l.local_areas,0,1);V("lights","clustered",l.clustered,0,1);
    V("lights","gain",l.local_gain,0,10);
    V("ibl","enabled",l.ibl,0,1);V("ibl","rotation",l.environment_rotation,-180,180);
    V("ibl","exposure",l.environment_exposure,-10,10);
    int mode=int(l.ambient_occlusion);V("ao","mode",mode,0,1);
    if constexpr(!std::is_const_v<L>)l.ambient_occlusion=AmbientOcclusionRequest(mode);
    V("ao","radius",l.ao_radius,.0001,.5);V("ao","strength",l.ao_strength,0,4);
    V("ao","bias",l.ao_bias,.00001,.01);V("ao","debug",l.ao_debug,0,1);
    auto& s=l.sky;
    V("sky","model",s.model,0,1);V("sky","turbidity",s.turbidity,1,6);
    V("sky","enabled",s.enabled,0,1);V("sky","clouds",s.clouds,0,1);
    V("sky","cloud_shadows",s.cloud_shadows,0,1);V("sky","replace_imported",s.replace_imported,0,1);
    V("sky","exposure",s.exposure,.1,5);V("sky","rayleigh",s.rayleigh,0,3);V("sky","mie",s.mie,0,4);
    V("sky","coverage",s.coverage,0,1);V("sky","density",s.density,0,10);
    V("sky","base_height",s.base_height,100,12000);V("sky","thickness",s.thickness,100,6000);
    V("sky","scale",s.scale,.1,3);V("sky","wind_speed",s.wind_speed,0,60);
    V("sky","wind_angle",s.wind_angle,-180,180);V("sky","observer_height",s.observer_height,1,20000);
    V("sky","meters_per_unit",s.meters_per_unit,1,100000);V("sky","steps",s.steps,16,192);
    V("sky","cloud_blue_noise",s.cloud_blue_noise,0,1);
    auto& fog=l.fog;
    V("fog","enabled",fog.enabled,0,1);V("fog","show_bounds",fog.show_bounds,0,1);
    V("fog","placement_distance",fog.placement_distance,.0001,20);V("fog","steps",fog.steps,16,128);
    V("fog","ambient",fog.ambient,0,1);V("fog","sun_gain",fog.sun_gain,0,10);
    V("fog","anisotropy",fog.anisotropy,-.8,.8);V("fog","sun_shadows",fog.sun_shadows,0,1);
    V("fog","shadow_softness",fog.shadow_softness,0,24);V("fog","debug_view",fog.debug_view,0,2);
    V("viewer","frustum_culling",culling,0,1);
    V("wind","enabled",l.wind.enabled,0,1);V("wind","paused",l.wind.paused,0,1);
    V("wind","strength",l.wind.strength,0,.08);V("wind","speed",l.wind.speed,0,5);
    V("wind","direction",l.wind.direction,-180,180);
    auto& rt=l.ray;
    V("ray_tracing","shadows",rt.shadows,0,1);V("ray_tracing","reflections",rt.reflections,0,1);
    V("ray_tracing","volume_shadows",rt.volume_shadows,0,1);V("ray_tracing","reflection_samples",rt.reflection_samples,1,8);
    V("ray_tracing","volume_stride",rt.volume_stride,1,16);V("ray_tracing","distance",rt.distance,.01,20);
    V("ray_tracing","bias",rt.bias,.000001,.01);V("ray_tracing","reflection_gain",rt.reflection_gain,0,2);
#undef V
}
template<class T> void Read(const Json& value,T& out,double lo,double hi) {
    if constexpr(std::is_same_v<T,bool>) {
        if(!value.is_boolean())throw std::runtime_error("Expected a boolean setting");out=value.get<bool>();
    } else {
        if(!value.is_number())throw std::runtime_error("Expected a numeric setting");
        const double number=value.get<double>();
        if(!std::isfinite(number))throw std::runtime_error("Setting is not finite");
        out=static_cast<T>(std::clamp(number,lo,hi));
    }
}
void ReadVector(const Json& value,std::array<float,3>& out,double lo,double hi) {
    if(!value.is_array()||value.size()!=3)throw std::runtime_error("Expected a three-component vector");
    for(unsigned i=0;i<3;++i)Read(value[i],out[i],lo,hi);
}
Json Encode(const LightingControls& controls,bool culling,const FlyCamera& camera,const std::filesystem::path& source) {
    Json root={{"version",1},{"scene",Utf8(source)}};
    Fields(controls,culling,[&](const char* group,const char* name,const auto& value,double lo,double hi){
        using T=std::remove_cvref_t<decltype(value)>;
        if constexpr(std::is_same_v<T,bool>)root[group][name]=value;
        else {if(!std::isfinite(double(value)))throw std::runtime_error("Cannot save a non-finite setting");
              root[group][name]=static_cast<T>(std::clamp(double(value),lo,hi));}
    });
    root["fog"]["boxes"]=Json::array();
    for(unsigned i=0;i<controls.fog.count;++i) {
        const auto& b=controls.fog.boxes[i];
        for(const auto& vector:{b.position,b.size,b.color})for(float value:vector)
            if(!std::isfinite(value))throw std::runtime_error("Cannot save a non-finite fog box");
        if(!std::isfinite(b.density))throw std::runtime_error("Cannot save non-finite fog density");
        root["fog"]["boxes"].push_back({{"position",b.position},{"size",b.size},{"color",b.color},{"density",b.density},{"enabled",b.enabled}});
    }
    for(float value:camera.position)if(!std::isfinite(value))throw std::runtime_error("Cannot save a non-finite camera");
    if(!std::isfinite(camera.yaw)||!std::isfinite(camera.pitch))throw std::runtime_error("Cannot save a non-finite camera");
    root["camera"]={{"position",camera.position},{"yaw",camera.yaw},{"pitch",camera.pitch},{"speed_multiplier",camera.SpeedMultiplier()}};
    return root;
}
void Decode(const Json& root,const std::filesystem::path& source,LightingControls& controls,bool& culling,FlyCamera& camera) {
    if(!root.is_object()||!root.contains("version")||root.at("version")!=1)throw std::runtime_error("Unsupported settings version");
    if(!root.contains("scene")||!root.at("scene").is_string())throw std::runtime_error("Missing scene identity");
    std::error_code ec;
    if(!std::filesystem::equivalent(std::filesystem::u8path(root.at("scene").get<std::string>()),source,ec))
        throw std::runtime_error("Settings belong to a different scene");
    auto candidate=controls;auto pose=camera;bool candidateCulling=culling;
    Fields(candidate,candidateCulling,[&](const char* group,const char* name,auto& value,double lo,double hi){
        if(root.contains(group)) {
            if(!root.at(group).is_object())throw std::runtime_error("Invalid settings section");
            if(root.at(group).contains(name))Read(root.at(group).at(name),value,lo,hi);
        }
    });
    if(root.contains("fog")&&root.at("fog").contains("boxes")) {
        const auto& boxes=root.at("fog").at("boxes");
        if(!boxes.is_array()||boxes.size()>FogControls::capacity)throw std::runtime_error("Invalid fog box count");
        candidate.fog.count=unsigned(boxes.size());candidate.fog.selected=0;
        for(unsigned i=0;i<boxes.size();++i) {
            const auto& value=boxes[i];auto& box=candidate.fog.boxes[i];box=FogBox{};
            if(!value.is_object())throw std::runtime_error("Invalid fog box");
            ReadVector(value.at("position"),box.position,-1e9,1e9);ReadVector(value.at("size"),box.size,.00001,40);
            ReadVector(value.at("color"),box.color,0,1);Read(value.at("density"),box.density,0,100000);
            Read(value.at("enabled"),box.enabled,0,1);
        }
    }
    if(root.contains("camera")) {
        const auto& value=root.at("camera");auto position=camera.position;float yaw=camera.yaw,pitch=camera.pitch,speed=camera.SpeedMultiplier();
        if(!value.is_object())throw std::runtime_error("Invalid camera settings");
        if(value.contains("position"))ReadVector(value.at("position"),position,-1e9,1e9);
        if(value.contains("yaw"))Read(value.at("yaw"),yaw,-1e9,1e9);
        if(value.contains("pitch"))Read(value.at("pitch"),pitch,-1.553343,1.553343);
        if(value.contains("speed_multiplier"))Read(value.at("speed_multiplier"),speed,.02,20);
        pose.SetPose(position,yaw,pitch);pose.SetSpeedMultiplier(speed);
    }
    controls=std::move(candidate);culling=candidateCulling;camera=pose;
}
std::uint64_t Fingerprint(const LightingControls& controls,bool culling,const FlyCamera& camera) {
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){for(auto byte:std::as_bytes(std::span(&value,1))){hash^=std::to_integer<unsigned char>(byte);hash*=1099511628211ull;}};
    Fields(controls,culling,[&](const char*,const char*,const auto& value,double,double){add(value);});
    add(controls.fog.count);
    for(unsigned i=0;i<controls.fog.count;++i) {
        const auto& box=controls.fog.boxes[i];add(box.position);add(box.size);add(box.color);add(box.density);add(box.enabled);
    }
    add(camera.position);add(camera.yaw);add(camera.pitch);add(camera.SpeedMultiplier());return hash;
}
}
SceneSettingsSession::~SceneSettingsSession(){Flush();}
void SceneSettingsSession::Open(const std::filesystem::path& scene,const std::filesystem::path& overrideFile,
    LightingControls& controls,bool& culling,FlyCamera& camera) {
    try {
        source_=std::filesystem::weakly_canonical(scene);
        file_=overrideFile.empty()?(std::filesystem::is_directory(source_)?source_/"artEngine.settings.json":
            std::filesystem::path(source_.wstring()+L".artEngine.settings.json")):std::filesystem::absolute(overrideFile);
        status_.enabled=true;status_.path=Utf8(file_);expectedExists_=std::filesystem::exists(file_);
        if(expectedExists_) {
            if(std::filesystem::file_size(file_)>1024*1024)throw std::runtime_error("Settings file exceeds 1 MiB");
            stamp_=std::filesystem::last_write_time(file_);
            std::ifstream input(file_);if(!input)throw std::runtime_error("Cannot read settings file");
            const auto root=Json::parse(input);Decode(root,source_,controls,culling,camera);loaded_=true;
            status_.message="Loaded; autosave active";std::cout<<"Scene settings loaded: "<<status_.path<<"\n";
        } else {status_.dirty=true;status_.message="New scene settings; autosave pending";}
        hash_=Fingerprint(controls,culling,camera);snapshot_=controls;culling_=culling;camera_=camera;
    } catch(const std::exception& e) {
        status_.failed=status_.blocked=true;status_.message=std::string("Autosave paused: ")+e.what();
        std::cerr<<"Scene settings: "<<status_.message<<" ("<<status_.path<<")\n";
    }
}
void SceneSettingsSession::Tick(const LightingControls& controls,bool culling,const FlyCamera& camera,std::uint64_t nowMs) {
    if(!status_.enabled||status_.blocked)return;
    try {
        const auto hash=Fingerprint(controls,culling,camera);
        if(hash!=hash_) {snapshot_=controls;culling_=culling;camera_=camera;hash_=hash;status_.dirty=true;}
        if(status_.save_requested||(status_.dirty&&nowMs-lastAttempt_>=750)) {
            lastAttempt_=nowMs;status_.save_requested=false;Save();
        }
    } catch(const std::exception& e){status_.failed=true;status_.message=e.what();}
}
void SceneSettingsSession::AdoptRuntimeOverrides(const LightingControls& controls,bool culling,const FlyCamera& camera) {
    if(!status_.enabled||status_.blocked)return;
    hash_=Fingerprint(controls,culling,camera);snapshot_=controls;culling_=culling;camera_=camera;
}
bool SceneSettingsSession::Flush(){if(!status_.enabled||!status_.dirty)return true;return !status_.blocked&&Save();}
bool SceneSettingsSession::Save() {
    if(status_.blocked)return false;
    auto temporary=file_;temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
    try {
        pending_=Encode(snapshot_,culling_,camera_,source_).dump(2)+"\n";
        const bool exists=std::filesystem::exists(file_);
        if(exists!=expectedExists_||(exists&&std::filesystem::last_write_time(file_)!=stamp_)) {
            status_.blocked=true;throw std::runtime_error("Settings changed externally; reopen the scene before saving");
        }
        std::filesystem::create_directories(file_.parent_path());
        {std::ofstream output(temporary,std::ios::binary|std::ios::trunc);if(!output)throw std::runtime_error("Cannot create settings temporary file");
         output<<pending_;output.flush();if(!output)throw std::runtime_error("Cannot write settings temporary file");}
        if(!MoveFileExW(temporary.c_str(),file_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace settings file (Windows error "+std::to_string(GetLastError())+")");
        expectedExists_=true;stamp_=std::filesystem::last_write_time(file_);
        status_.dirty=status_.failed=false;status_.message="Saved; autosave active";
        std::cout<<"Scene settings saved: "<<status_.path<<"\n";return true;
    } catch(const std::exception& e) {
        std::error_code ignored;std::filesystem::remove(temporary,ignored);
        const auto error=std::string("Settings save failed: ")+e.what();
        if(status_.message!=error)std::cerr<<error<<"\n";
        status_.failed=true;status_.message=error;return false;
    }
}
}
