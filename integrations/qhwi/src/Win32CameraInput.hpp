#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "FlyCamera.hpp"
#include <array>

namespace art::qhwi_adapter {
// One explicit mapping, shared by message input and documentation. Bindings use
// virtual keys, so keyboard layout changes retain familiar WASD labels.
struct CameraBindings {
    unsigned forward='W', backward='S', left='A', right='D', down='Q', up='E';
    unsigned boost=VK_SHIFT, precision=VK_CONTROL, reset='R';
};
class Win32CameraInput {
public:
    explicit Win32CameraInput(bool enabled) : enabled_(enabled) {}
    ~Win32CameraInput() {
        Unregister();
        if (window_ && IsWindow(window_)) {
            SetWindowLongPtrW(window_,GWLP_USERDATA,0);
            DestroyWindow(window_);
        }
    }
    bool Register(HWND window) {
        window_ = window;
        if (!enabled_) return true;
        RAWINPUTDEVICE mouse{0x01, 0x02, 0, window};
        registered_ = RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != FALSE;
        return registered_;
    }
    void Unregister() {
        ReleaseLook();
        if (registered_) {
            RAWINPUTDEVICE mouse{0x01, 0x02, RIDEV_REMOVE, nullptr};
            RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
            registered_ = false;
        }
    }
    bool IsLooking() const noexcept { return looking_; }
    CameraFrameInput Consume() {
        frame_.focused = window_ && GetFocus() == window_ && !IsIconic(window_);
        const auto held=[&](unsigned key) { return keys_[key] ? 1.f : 0.f; };
        frame_.forward=held(bindings_.forward)-held(bindings_.backward);
        frame_.right=held(bindings_.right)-held(bindings_.left);
        frame_.up=held(bindings_.up)-held(bindings_.down);
        frame_.look_right=held(VK_RIGHT)-held(VK_LEFT);
        frame_.look_up=held(VK_UP)-held(VK_DOWN);
        frame_.boost=keys_[bindings_.boost]; frame_.precision=keys_[bindings_.precision];
        frame_.mouse_look=looking_;
        const auto result=frame_;
        frame_.mouse_x=frame_.mouse_y=frame_.speed_steps=0;
        frame_.reset=frame_.select=frame_.delete_selected=false;
        return result;
    }
    bool Handle(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (!enabled_) return false;
        switch(message) {
        case WM_LBUTTONDOWN:
            if(!looking_) {
                SetFocus(window);
                frame_.select=true;
                frame_.select_x=static_cast<float>(static_cast<short>(LOWORD(lParam)));
                frame_.select_y=static_cast<float>(static_cast<short>(HIWORD(lParam)));
            }
            return false;
        case WM_RBUTTONDOWN:
            SetFocus(window); BeginLook(window); return true;
        case WM_RBUTTONUP:
            ReleaseLook(); return true;
        case WM_SETCURSOR:
            if (looking_) { SetCursor(nullptr); return true; }
            break;
        case WM_INPUT: {
            RAWINPUT raw{}; UINT size=sizeof(raw);
            const auto received=GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam),RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));
            if (received != UINT(-1) && received == size && received >= sizeof(RAWINPUTHEADER)
                && raw.header.dwType==RIM_TYPEMOUSE && !(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)
                && looking_ && GetFocus()==window) {
                frame_.mouse_x+=static_cast<float>(raw.data.mouse.lLastX);
                frame_.mouse_y+=static_cast<float>(raw.data.mouse.lLastY);
            }
            // DefWindowProc performs the required foreground WM_INPUT cleanup.
            break;
        }
        case WM_MOUSEWHEEL:
            if (GetFocus()==window) frame_.speed_steps+=static_cast<short>(HIWORD(wParam))/static_cast<float>(WHEEL_DELTA);
            return true;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (wParam<keys_.size()) keys_[wParam]=true;
            if (wParam==bindings_.reset && !(lParam & (1LL<<30))) frame_.reset=true;
            if (wParam==VK_DELETE && !(lParam & (1LL<<30))) frame_.delete_selected=true;
            if (wParam==VK_ESCAPE) ReleaseLook();
            // Preserve normal Alt+F4/system-key handling.
            return message==WM_KEYDOWN;
        case WM_KEYUP: case WM_SYSKEYUP:
            if (wParam<keys_.size()) keys_[wParam]=false;
            return message==WM_KEYUP;
        case WM_KILLFOCUS: case WM_CANCELMODE:
            keys_.fill(false); frame_={}; ReleaseLook(); break;
        case WM_ACTIVATEAPP:
            if (!wParam) { keys_.fill(false); frame_={}; ReleaseLook(); } break;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lParam)!=window) ReleaseLook(); break;
        case WM_SIZE:
            if (wParam==SIZE_MINIMIZED) { keys_.fill(false); frame_={}; ReleaseLook(); }
            else if (looking_) ConfineCursor(window);
            break;
        case WM_MOVE:
            if (looking_) ConfineCursor(window); break;
        case WM_DESTROY:
            Unregister(); break;
        }
        return false;
    }
private:
    void ConfineCursor(HWND window) {
        RECT client{}; GetClientRect(window,&client);
        POINT topLeft{client.left,client.top}, bottomRight{client.right,client.bottom};
        ClientToScreen(window,&topLeft); ClientToScreen(window,&bottomRight);
        RECT screen{topLeft.x,topLeft.y,bottomRight.x,bottomRight.y}; ClipCursor(&screen);
    }
    void BeginLook(HWND window) {
        if (looking_) return;
        GetCursorPos(&saved_cursor_); looking_=true;
        frame_.mouse_x=frame_.mouse_y=0;
        SetCapture(window); ConfineCursor(window); SetCursor(nullptr);
    }
    void ReleaseLook() {
        if (!looking_) return;
        looking_=false; frame_.mouse_x=frame_.mouse_y=0;
        ClipCursor(nullptr);
        if (GetCapture()==window_) ReleaseCapture();
        SetCursor(LoadCursor(nullptr,IDC_ARROW));
        if (GetForegroundWindow()==window_) SetCursorPos(saved_cursor_.x,saved_cursor_.y);
    }
    bool enabled_=false, registered_=false, looking_=false;
    HWND window_=nullptr;
    POINT saved_cursor_{};
    CameraBindings bindings_;
    std::array<bool,256> keys_{};
    CameraFrameInput frame_;
};
} // namespace art::qhwi_adapter
