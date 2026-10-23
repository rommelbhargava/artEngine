#pragma once
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <vector>
namespace art::animation {
struct Key { float time{}; float value{}; };
inline float Sample(std::vector<Key> keys,float time) {
    if(keys.empty())return 0;
    std::sort(keys.begin(),keys.end(),[](auto a,auto b){return a.time<b.time;});
    if(time<=keys.front().time)return keys.front().value;
    if(time>=keys.back().time)return keys.back().value;
    for(std::size_t i=1;i<keys.size();++i)if(time<=keys[i].time) {
        const auto& a=keys[i-1];const auto& b=keys[i];const float t=(time-a.time)/(b.time-a.time);
        return a.value+(b.value-a.value)*std::clamp(t,0.f,1.f);
    }
    return keys.back().value;
}
class Playback {
public:
    explicit Playback(float duration=0):duration_(std::max(0.f,duration)){}
    void Advance(float seconds){time_+=std::max(0.f,seconds);if(duration_>0)time_=std::fmod(time_,duration_);}
    float time()const noexcept{return time_;}
private:
    float duration_{},time_{};
};
}
