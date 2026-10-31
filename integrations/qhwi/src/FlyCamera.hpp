#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace art::qhwi_adapter {
struct CameraFrameInput {
    float forward = 0, right = 0, up = 0;
    float look_right = 0, look_up = 0;
    float mouse_x = 0, mouse_y = 0, speed_steps = 0;
    float select_x = 0, select_y = 0;
    bool focused = true, mouse_look = false, boost = false, precision = false, reset = false;
    bool select = false, delete_selected = false;
};
struct FlyCameraSettings {
    float base_speed = 0.45f;
    float mouse_sensitivity = 0.0025f; // radians per raw mouse count
    float keyboard_look_speed = 1.4f; // radians per second
    float movement_smoothing = 0.10f; // exponential time constants, seconds
    float look_smoothing = 0.035f;
};
class FlyCamera {
public:
    explicit FlyCamera(FlyCameraSettings settings = {}) : settings_(settings) { Reset(); }
    float SpeedMultiplier()const noexcept{return speed_multiplier_;}
    void SetSpeedMultiplier(float value)noexcept{speed_multiplier_=std::clamp(value,.02f,20.f);}
    void Reset() noexcept {
        position = reset_position_; yaw = reset_yaw_; pitch = reset_pitch_;
        velocity_ = {}; target_yaw_ = yaw; target_pitch_ = pitch; speed_multiplier_ = 1;
    }
    void SetPose(std::array<float,3> location,float yawRadians,float pitchRadians) noexcept {
        position=location;yaw=target_yaw_=yawRadians;
        pitch=target_pitch_=std::clamp(pitchRadians,-1.553343f,1.553343f);
        velocity_={};
        reset_position_=position;reset_yaw_=yaw;reset_pitch_=pitch;
    }
    void Update(const CameraFrameInput& input, float elapsed) noexcept {
        if (!input.focused) {
            velocity_ = {}; target_yaw_ = yaw; target_pitch_ = pitch;
            return;
        }
        if (input.reset) { Reset(); return; }
        const float dt = std::clamp(elapsed, 0.0f, 0.1f);
        speed_multiplier_ = std::clamp(speed_multiplier_ * std::pow(1.2f, input.speed_steps), 0.02f, 20.0f);
        constexpr float pitch_limit = 1.553343f; // 89 degrees
        if (input.mouse_look || input.look_right != 0 || input.look_up != 0) {
            target_yaw_ += input.look_right * settings_.keyboard_look_speed * dt;
            target_pitch_ += input.look_up * settings_.keyboard_look_speed * dt;
            if (input.mouse_look) {
                target_yaw_ += input.mouse_x * settings_.mouse_sensitivity;
                target_pitch_ -= input.mouse_y * settings_.mouse_sensitivity;
            }
            target_pitch_ = std::clamp(target_pitch_, -pitch_limit, pitch_limit);
            const float alpha = settings_.look_smoothing > 0 ? -std::expm1(-dt / settings_.look_smoothing) : 1.0f;
            yaw += (target_yaw_ - yaw) * alpha;
            pitch += (target_pitch_ - pitch) * alpha;
        } else {
            // Releasing look cancels residual rotation rather than drifting.
            target_yaw_ = yaw; target_pitch_ = pitch;
        }
        const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        std::array<float, 3> desired{
            sy * cp * input.forward + cy * input.right,
            sp * input.forward + input.up,
            -cy * cp * input.forward + sy * input.right};
        const float length = std::sqrt(desired[0]*desired[0] + desired[1]*desired[1] + desired[2]*desired[2]);
        const float speed = settings_.base_speed * speed_multiplier_ * (input.boost ? 4.0f : 1.0f) * (input.precision ? 0.2f : 1.0f);
        const float scale = length > 1.0f ? speed / length : speed;
        const float tau = settings_.movement_smoothing;
        const float decay = tau > 0 ? std::exp(-dt / tau) : 0;
        for (std::size_t axis=0; axis<3; ++axis) {
            desired[axis] *= scale;
            // Exact integral for exponential acceleration toward constant target
            // velocity: movement doesn't depend on the render frame rate.
            position[axis] += desired[axis]*dt + (velocity_[axis]-desired[axis])*tau*(1-decay);
            velocity_[axis] = desired[axis] + (velocity_[axis]-desired[axis])*decay;
        }
    }
    std::array<float,3> position{};
    float yaw = 0, pitch = 0;
private:
    FlyCameraSettings settings_;
    std::array<float,3> reset_position_{0,0.1f,2.4f};
    float reset_yaw_=0,reset_pitch_=-0.08f;
    std::array<float,3> velocity_{};
    float target_yaw_ = 0, target_pitch_ = 0, speed_multiplier_ = 1;
};
} // namespace art::qhwi_adapter
