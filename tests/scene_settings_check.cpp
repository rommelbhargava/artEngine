#include "SceneSettings.hpp"
#include <qre/thirdparty/nlohmann/json.hpp>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fstream>
#include <iostream>
#include <limits>
using namespace art::qhwi_adapter;
using Json=nlohmann::json;
namespace fs=std::filesystem;
int main() {
    const auto root=fs::temp_directory_path()/(L"artEngine-settings-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!fs::create_directory(root))return 1;
    unsigned checks=0;
    const auto check=[&](bool value){++checks;if(!value){std::cerr<<"Settings check failed: "<<checks<<"; fixtures: "<<root<<"\n";std::exit(1);}};
    const auto write=[](const fs::path& path,const Json& value){std::ofstream(path)<<value.dump(2);};
    const auto read=[](const fs::path& path){std::ifstream input(path);return Json::parse(input);};
    const auto scene=root/"scene";fs::create_directory(scene);
    const auto file=scene/"artEngine.settings.json";
    LightingControls controls;bool culling=false;FlyCamera camera;
    controls.sun_animation=true;controls.sun_day_seconds=180;controls.sun_phase=1.2f;
    controls.sky.model=1;controls.sky.turbidity=3.75f;controls.sky.steps=192;controls.sky.cloud_blue_noise=false;
    controls.sky.coverage=.37f;controls.intensity=7;controls.ambient_occlusion=AmbientOcclusionRequest::Ssao;
    controls.fog.count=2;controls.fog.boxes[1].position={1,2,3};controls.fog.boxes[1].enabled=false;
    controls.fog.shadow_softness=8;controls.fog.debug_view=1;
    controls.wind.enabled=false;controls.wind.paused=true;controls.wind.strength=.06f;controls.wind.speed=2;controls.wind.direction=75;
    controls.ray.shadows=true;controls.ray.reflections=true;controls.ray.volume_shadows=true;
    controls.ray.reflection_samples=4;controls.ray.volume_stride=8;controls.ray.bias=.00002f;
    camera.SetPose({1,2,3},.8f,-.2f);camera.SetSpeedMultiplier(2);
    {
        SceneSettingsSession session;session.Open(scene,{},controls,culling,camera);
        check(session.Status().enabled&&!session.Loaded()&&!session.Status().failed);
        session.Tick(controls,culling,camera,0);check(!fs::exists(file));
        session.Tick(controls,culling,camera,800);check(fs::exists(file));
        auto initial=read(file);check(initial["version"]==1&&initial["fog"]["boxes"].size()==2);
        check(!initial.contains("gpu_ms")&&!initial["sun"].contains("shadow_casters"));
        controls.sky.coverage=.72f;controls.fog.boxes[1].position={4,5,6};controls.ao_strength=2.5f;
        session.Tick(controls,culling,camera,900);check(session.Status().dirty&&read(file)==initial);
        session.Tick(controls,culling,camera,1600);check(!session.Status().dirty);
        check(read(file)["sky"]["coverage"]==controls.sky.coverage);
        const auto stamp=fs::last_write_time(file);
        controls.shadow_casters=987;controls.shadow_cache_hit=true;controls.sampled_depth_available=true;
        controls.wind.vertices=123456;
        controls.ray.ready=true;controls.ray.available=true;controls.ray.lighting_ms=2;controls.ray.status="Runtime only";
        session.Tick(controls,culling,camera,2400);check(!session.Status().dirty&&fs::last_write_time(file)==stamp);
        camera.SetPose({4,3,2},1,.2f);session.Tick(controls,culling,camera,2500);
        controls.sky.wind_speed=31;session.Tick(controls,culling,camera,2600);
        check(session.Status().dirty);check(session.Flush());
    }
    const auto saved=read(file);
    {
        LightingControls restored;bool restoredCulling=true;FlyCamera restoredCamera;
        SceneSettingsSession session;session.Open(scene,{},restored,restoredCulling,restoredCamera);
        check(session.Loaded()&&!session.Status().failed);
        check(restored.sun_animation&&restored.sun_day_seconds==180&&std::abs(restored.sun_phase-1.2f)<1e-6f);
        check(restored.sky.model==1&&restored.sky.turbidity==3.75f&&restored.sky.steps==192&&!restored.sky.cloud_blue_noise);
        check(restored.sky.coverage==.72f&&restored.sky.wind_speed==31&&restored.intensity==7);
        check(restored.fog.count==2&&restored.fog.boxes[1].position==std::array<float,3>{4,5,6}&&!restored.fog.boxes[1].enabled);
        check(restored.fog.shadow_softness==8&&restored.fog.debug_view==1);
        check(!restored.wind.enabled&&restored.wind.paused&&restored.wind.strength==.06f&&restored.wind.speed==2&&restored.wind.direction==75);
        check(restored.wind.vertices==0&&!saved["wind"].contains("vertices"));
        check(restored.ray.shadows&&restored.ray.reflections&&restored.ray.volume_shadows);
        check(restored.ray.reflection_samples==4&&restored.ray.volume_stride==8&&restored.ray.bias==.00002f);
        check(!restored.ray.ready&&!restored.ray.available&&restored.ray.lighting_ms==0);
        check(restored.ambient_occlusion==AmbientOcclusionRequest::Ssao&&restored.ao_strength==2.5f&&!restoredCulling);
        check(restoredCamera.position==std::array<float,3>{4,3,2}&&restoredCamera.yaw==1&&restoredCamera.SpeedMultiplier()==2);
        session.Status().save_requested=true;session.Tick(restored,restoredCulling,restoredCamera,3000);
        check(read(file)==saved);
        restored.fog.count=0;session.Tick(restored,restoredCulling,restoredCamera,3100);check(session.Flush());
        check(read(file)["fog"]["boxes"].empty());
    }
    {
        const auto overrideFile=root/"runtime-override.json";
        auto stored=saved;stored["ray_tracing"]["reflections"]=false;write(overrideFile,stored);
        LightingControls loaded;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(scene,overrideFile,loaded,visible,pose);check(session.Loaded()&&!loaded.ray.reflections);
        loaded.ray.reflections=true;session.AdoptRuntimeOverrides(loaded,visible,pose);
        session.Tick(loaded,visible,pose,5000);check(!session.Status().dirty&&read(overrideFile)==stored);
        loaded.intensity=4;session.Tick(loaded,visible,pose,6000);check(session.Flush());
        check(read(overrideFile)["ray_tracing"]["reflections"]==true);
    }
    const auto other=root/"other";fs::create_directory(other);
    {
        LightingControls restored;bool visible=true;FlyCamera pose;
        SceneSettingsSession session;session.Open(other,file,restored,visible,pose);
        check(session.Status().blocked&&!session.Loaded());check(restored.sky.coverage==.55f);
        session.Tick(restored,visible,pose,10000);session.Flush();check(read(file)["fog"]["boxes"].empty());
    }
    const auto bad=root/"bad.json";
    for(unsigned scenario=0;scenario<6;++scenario) {
        auto invalid=saved;
        if(scenario==0)std::ofstream(bad)<<"{broken";
        if(scenario==1){invalid["version"]=99;write(bad,invalid);}
        if(scenario==2){invalid["sky"]["enabled"]="yes";write(bad,invalid);}
        if(scenario==3){invalid["fog"]["boxes"][0]["position"]={1,2};write(bad,invalid);}
        if(scenario==4)std::ofstream(bad)<<std::string(1024*1024+1,'x');
        if(scenario==5){while(invalid["fog"]["boxes"].size()<4)invalid["fog"]["boxes"].push_back(invalid["fog"]["boxes"][0]);write(bad,invalid);}
        const auto size=fs::file_size(bad);const auto stamp=fs::last_write_time(bad);
        LightingControls restored;bool visible=true;FlyCamera pose;const auto initialPose=pose.position;
        SceneSettingsSession session;session.Open(scene,bad,restored,visible,pose);
        check(session.Status().blocked&&session.Status().failed&&!session.Loaded());
        check(restored.intensity==3&&pose.position==initialPose);session.Tick(restored,visible,pose,9999);session.Flush();
        check(fs::file_size(bad)==size&&fs::last_write_time(bad)==stamp);
    }
    {
        auto values=saved;values["sky"]["coverage"]=99;values["sky"]["steps"]=1000;
        const auto clampFile=root/"clamp.json";write(clampFile,values);
        LightingControls restored;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(scene,clampFile,restored,visible,pose);check(session.Loaded());
        check(restored.sky.coverage==1&&restored.sky.steps==192);
    }
    {
        const auto blocked=root/"not-a-directory";std::ofstream(blocked)<<"unchanged";
        LightingControls restored;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(scene,blocked/"settings.json",restored,visible,pose);session.Tick(restored,visible,pose,10000);
        check(session.Status().failed&&fs::file_size(blocked)==9);
    }
    {
        LightingControls restored;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(scene,{},restored,visible,pose);check(session.Loaded());
        auto changed=read(file);changed["sun"]["azimuth"]=123;write(file,changed);
        fs::last_write_time(file,fs::last_write_time(file)+std::chrono::seconds(2));
        restored.sky.coverage=.1f;session.Tick(restored,visible,pose,10000);
        check(session.Status().blocked&&read(file)==changed);
    }
    {
        const auto gltf=root/"asset.gltf";std::ofstream(gltf)<<"{}";
        LightingControls restored;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(gltf,{},restored,visible,pose);session.Tick(restored,visible,pose,10000);
        check(fs::exists(root/"asset.gltf.artEngine.settings.json"));
    }
    {
        LightingControls restored;bool visible=true;FlyCamera pose;SceneSettingsSession session;
        session.Open(scene,{},restored,visible,pose);const auto original=read(file);
        restored.fog.count=1;restored.fog.boxes[0].color[0]=std::numeric_limits<float>::quiet_NaN();
        session.Tick(restored,visible,pose,10000);
        check(session.Status().failed&&!session.Flush()&&read(file)==original);
    }
    {
        const auto unicode=root/fs::path(u8"scène-测试");fs::create_directory(unicode);
        LightingControls restored;bool visible=true;FlyCamera pose;
        {SceneSettingsSession session;session.Open(unicode,{},restored,visible,pose);check(session.Flush());}
        SceneSettingsSession session;session.Open(unicode,{},restored,visible,pose);check(session.Loaded());
    }
    fs::remove_all(root);std::cout<<checks<<" scene settings checks passed\n";
}
