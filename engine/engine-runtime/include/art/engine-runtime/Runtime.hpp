#pragma once
#include <art/core/Result.hpp>
#include <functional>
#include <deque>
#include <vector>
namespace art::engine_runtime {
enum class State { Stopped, Starting, Running, Stopping, Faulted };
struct Stage { const char* name{}; std::function<Result<void>()> start; std::function<void()> stop; bool gpu{false}; };
struct Options { bool headless{false}; };
class Runtime {
public:
    explicit Runtime(std::vector<Stage> stages, Options options = {}):stages_(std::move(stages)), options_(options), started_(stages_.size(), false){}
    State state()const noexcept{return state_;}
    Result<void> Start() {
        if(state_==State::Running)return Result<void>::Success();
        if(state_!=State::Stopped)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Runtime is not stopped"});
        state_=State::Starting;std::size_t started=0;
        for(;started<stages_.size();++started) {
            if(options_.headless && stages_[started].gpu) continue;
            auto result=stages_[started].start?stages_[started].start():Result<void>::Success();
            if(!result) { rollback(); state_=State::Faulted; return result; }
            started_[started]=true;
        }
        state_=State::Running;return Result<void>::Success();
    }
    Result<void> Stop() {
        if(state_==State::Stopped)return Result<void>::Success();
        if(state_!=State::Running&&state_!=State::Faulted)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Runtime is not running"});
        state_=State::Stopping;rollback();state_=State::Stopped;return Result<void>::Success();
    }
    Result<void> QueueCommand(std::function<Result<void>()> command) {
        if(state_!=State::Running)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Commands require a running runtime"});
        commands_.push_back(std::move(command)); return Result<void>::Success();
    }
    Result<void> ProcessSafePoint() {
        if(state_!=State::Running)return Result<void>::Failure(Error{ErrorCode::InvalidArgument,"Safe points require a running runtime"});
        while(!commands_.empty()) { auto command=std::move(commands_.front()); commands_.pop_front(); auto result=command?command():Result<void>::Success(); if(!result)return result; }
        return Result<void>::Success();
    }
private:
    void rollback() { for(std::size_t i=stages_.size();i>0;--i) if(started_[i-1]) { if(stages_[i-1].stop)stages_[i-1].stop(); started_[i-1]=false; } }
    std::vector<Stage> stages_; Options options_; std::vector<bool> started_; std::deque<std::function<Result<void>()>> commands_; State state_=State::Stopped;
};
}
