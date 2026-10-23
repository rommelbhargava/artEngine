#pragma once
#include <art/core/Result.hpp>
#include <functional>
#include <vector>
namespace art::engine_runtime {
enum class State { Stopped, Starting, Running, Stopping, Faulted };
struct Stage { const char* name{}; std::function<Result<void>()> start; std::function<void()> stop; };
class Runtime {
public:
    explicit Runtime(std::vector<Stage> stages):stages_(std::move(stages)){}
    State state()const noexcept{return state_;}
    Result<void> Start() {
        if(state_==State::Running)return Result<void>::Success();
        if(state_!=State::Stopped)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Runtime is not stopped"});
        state_=State::Starting;std::size_t started=0;
        for(;started<stages_.size();++started) {
            auto result=stages_[started].start?stages_[started].start():Result<void>::Success();
            if(!result) { for(std::size_t i=started;i>0;--i)if(stages_[i-1].stop)stages_[i-1].stop(); state_=State::Faulted; return result; }
        }
        state_=State::Running;return Result<void>::Success();
    }
    Result<void> Stop() {
        if(state_==State::Stopped)return Result<void>::Success();
        if(state_!=State::Running&&state_!=State::Faulted)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Runtime is not running"});
        state_=State::Stopping;for(std::size_t i=stages_.size();i>0;--i)if(stages_[i-1].stop)stages_[i-1].stop();state_=State::Stopped;return Result<void>::Success();
    }
private:
    std::vector<Stage> stages_; State state_=State::Stopped;
};
}
