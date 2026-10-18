#include "Win32CameraInput.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace art::qhwi_adapter;
namespace {
void Check(bool condition,const char* message) {
    if(!condition) { std::cerr << message << '\n'; std::exit(1); }
}
float Distance(const std::array<float,3>& a,const std::array<float,3>& b) {
    float sum=0;for(int i=0;i<3;++i)sum+=(a[i]-b[i])*(a[i]-b[i]);return std::sqrt(sum);
}
FlyCamera Travel(int frames,CameraFrameInput input) {
    FlyCamera camera;for(int i=0;i<frames;++i)camera.Update(input,1.f/frames);return camera;
}
}
int main() {
    const CameraFrameInput forward{.forward=1};
    const auto at30=Travel(30,forward), at240=Travel(240,forward);
    Check(Distance(at30.position,at240.position)<0.0001f,"Movement differs between 30 and 240 FPS");
    FlyCamera initial;
    Check(at30.position[2]<initial.position[2],"Forward must approach the scene");
    Check(at30.position[1]<initial.position[1],"Forward must follow the camera pitch");
    const auto diagonal=Travel(60,{.forward=1,.right=1});
    Check(std::abs(Distance(diagonal.position,initial.position)-Distance(at30.position,initial.position))<0.0001f,
          "Diagonal movement must not exceed cardinal speed");
    const auto boost=Travel(60,{.forward=1,.boost=true});
    const auto precision=Travel(60,{.forward=1,.precision=true});
    Check(std::abs(Distance(boost.position,initial.position)/Distance(at30.position,initial.position)-4)<0.001f,"Boost multiplier incorrect");
    Check(std::abs(Distance(precision.position,initial.position)/Distance(at30.position,initial.position)-0.2f)<0.001f,"Precision multiplier incorrect");
    FlyCamera smooth;
    const auto before=smooth.position;
    smooth.Update(forward,1.f/60);
    Check(Distance(smooth.position,before)<0.45f/60,"Movement should accelerate smoothly");
    const auto moving=smooth.position;
    smooth.Update({},1.f/60);
    Check(Distance(smooth.position,moving)>0,"Release should decelerate smoothly");
    for(int i=0;i<120;++i)smooth.Update({},1.f/60);
    const auto stopped=smooth.position;smooth.Update({},1.f/60);
    Check(Distance(stopped,smooth.position)<1e-6f,"Movement did not settle");
    FlyCamera mouse;
    mouse.Update({.mouse_x=80,.mouse_y=-40,.mouse_look=true},1.f/60);
    Check(mouse.yaw>0 && mouse.pitch>initial.pitch,"Mouse direction mapping is reversed");
    Check(mouse.yaw<80*0.0025f,"Mouse rotation should be smoothed");
    const auto yaw=mouse.yaw;mouse.Update({},1.f/60);
    Check(mouse.yaw==yaw,"Releasing look must cancel rotation drift");
    mouse.Update({.mouse_y=-100000,.mouse_look=true},0.1f);
    Check(mouse.pitch<=1.553344f,"Pitch exceeds the 89 degree limit");
    FlyCamera focused;
    for(int i=0;i<30;++i)focused.Update(forward,1.f/60);
    const auto unfocused=focused.position;
    focused.Update({.forward=1,.mouse_x=500,.focused=false,.mouse_look=true},1.f/60);
    Check(focused.position==unfocused,"Focus loss must stop all movement immediately");
    focused.Update({},1.f/60);
    Check(focused.position==unfocused,"Stale movement survived focus regain");
    focused.Update({.reset=true},1.f/60);
    Check(focused.position==initial.position && focused.yaw==initial.yaw && focused.pitch==initial.pitch,"Reset must restore the camera pose");
    FlyCamera scroll;
    scroll.Update({.speed_steps=1},1.f/60);
    for(int i=0;i<60;++i)scroll.Update(forward,1.f/60);
    Check(std::abs(Distance(scroll.position,initial.position)/Distance(at30.position,initial.position)-1.2f)<0.001f,"Wheel speed mapping incorrect");
    FlyCamera posed;
    posed.SetPose({0.2f,-0.1f,0.3f},1.2f,-0.2f);
    posed.Update({},0.1f);
    Check(std::abs(posed.yaw-1.2f)<1e-5f && std::abs(posed.pitch+0.2f)<1e-5f,
        "Explicit camera pose must survive smoothing without drifting");
    Check(Distance(posed.position,{0.2f,-0.1f,0.3f})<1e-5f,"Explicit camera position changed without input");
    posed.Update({.forward=1,.look_right=1},0.1f);
    posed.Update({.reset=true},0.1f);
    Check(Distance(posed.position,{0.2f,-0.1f,0.3f})<1e-5f && std::abs(posed.yaw-1.2f)<1e-5f,
        "Reset must restore the configured scene camera pose");
    Win32CameraInput mapping(true);
    mapping.Handle(nullptr,WM_KEYDOWN,'W',0);
    mapping.Handle(nullptr,WM_KEYDOWN,'D',0);
    mapping.Handle(nullptr,WM_KEYDOWN,VK_SHIFT,0);
    auto keys=mapping.Consume();
    Check(keys.forward==1 && keys.right==1 && keys.boost,"WASD and Shift mapping failed");
    mapping.Handle(nullptr,WM_KEYDOWN,'S',0);
    Check(mapping.Consume().forward==0,"Opposing key bindings must cancel");
    mapping.Handle(nullptr,WM_KEYUP,'S',0);
    Check(mapping.Consume().forward==1,"Key release mapping failed");
    mapping.Handle(nullptr,WM_KEYDOWN,'R',0);
    Check(mapping.Consume().reset,"Reset key must trigger once");
    mapping.Handle(nullptr,WM_KEYDOWN,'R',1LL<<30);
    Check(!mapping.Consume().reset,"Reset must ignore keyboard autorepeat");
    mapping.Handle(nullptr,WM_KILLFOCUS,0,0);
    keys=mapping.Consume();
    Check(keys.forward==0 && keys.right==0 && !keys.boost,"Focus loss must clear held key mappings");
    std::cout << "Camera checks passed: frame rate, diagonal speed, smoothing, mouse mapping, pitch, focus, reset and speed modifiers\n";
}
