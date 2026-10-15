#include <art/task-executors/ThreadPoolExecutor.hpp>
#include <array>
#include <barrier>
#include <iostream>
int main() {
    using namespace art;
    using namespace art::task;
    TaskGraph graph;
    auto a=graph.AddTask("left"), b=graph.AddTask("right"), c=graph.AddTask("join");
    if(!a||!b||!c) return 1;
    if(!graph.AddDependency(a.Value(),c.Value())||!graph.AddDependency(b.Value(),c.Value()))return 2;
    auto compiled=graph.Compile(); if(!compiled)return 3;
    std::barrier both(2);
    int left=0,right=0,total=0;
    std::array<ParallelTaskBinding,3> bindings{{
        {a.Value(),{},[&](std::stop_token){both.arrive_and_wait();left=20;return Result<void>::Success();},{}},
        {b.Value(),{},[&](std::stop_token){both.arrive_and_wait();right=22;return Result<void>::Success();},{}},
        {c.Value(),{},[&](std::stop_token){total=left+right;return Result<void>::Success();},{}}
    }};
    auto report=ThreadPoolExecutor(2).Run(compiled.Value(),bindings);
    if(!report||!report.Value().Succeeded()||total!=42)return 4;
    std::cout<<"Parallel branches joined: "<<total<<"\n";
    return 0;
}
