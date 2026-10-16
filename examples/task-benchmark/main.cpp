#include <art/task-executors/ThreadPoolExecutor.hpp>
#include <art/diagnostics/Diagnostics.hpp>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <numeric>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace art;
using namespace art::task;
namespace {
using Clock=std::chrono::steady_clock;
struct Counter : diagnostics::DiagnosticSink {
    std::atomic<std::uint64_t> count{0};
    void OnEvent(const diagnostics::DiagnosticEvent&) override {count.fetch_add(1,std::memory_order_relaxed);}
};
std::size_t Parse(const char* text,std::size_t maximum) {
    std::string value(text); std::size_t result=0;
    auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
    if(parsed.ec!=std::errc{}||parsed.ptr!=value.data()+value.size()||!result||result>maximum)
        throw std::runtime_error("Invalid positive benchmark argument");
    return result;
}
std::uint64_t Work(std::size_t index,std::size_t iterations) {
    std::uint64_t value=index+1;
    for(std::size_t i=0;i<iterations;++i)value=(value^static_cast<std::uint64_t>(i))*1099511628211ULL;
    return value;
}
struct Stats {double median,p95;};
template<class F> Stats Measure(std::size_t repeats,F&& run) {
    run(); // Untimed warmup; graph compilation is also outside timing.
    std::vector<double> samples;samples.reserve(repeats);
    for(std::size_t i=0;i<repeats;++i){
        auto start=Clock::now();run();
        samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
    }
    std::sort(samples.begin(),samples.end());
    auto median=samples[samples.size()/2];
    if(samples.size()%2==0)median=(median+samples[samples.size()/2-1])/2;
    return {median,samples[static_cast<std::size_t>(std::ceil(samples.size()*0.95))-1]};
}
}
int main(int argc,char** argv) {
    try {
        if(argc>5)throw std::runtime_error("Usage: art_task_benchmark [nodes repeats work_iterations workers]");
        const auto count=argc>1?Parse(argv[1],4096):256;
        const auto repeats=argc>2?Parse(argv[2],100):7;
        const auto work=argc>3?Parse(argv[3],1000000):2000;
        const auto workers=argc>4?Parse(argv[4],64):4;
        std::cerr<<"C++20 task benchmark; hardware_threads="<<std::thread::hardware_concurrency()
                 <<"; nodes="<<count<<"; repeats="<<repeats<<"; workers="<<workers<<"\n";
        std::cout<<std::setprecision(9);
        std::cout<<"shape,work_iterations,executor,trace,nodes,workers,repeats,median_ms,p95_ms,ns_per_task,tasks_per_second,delta_direct_ns_per_task,events,checksum\n";
        for(const std::string shape:{"wide","chain","diamond"}) {
            TaskGraph builder;std::vector<TaskId> ids;
            for(std::size_t i=0;i<count;++i)ids.push_back(builder.AddTask("work").Value());
            auto edge=[&](std::size_t a,std::size_t b){if(!builder.AddDependency(ids[a],ids[b]))throw std::runtime_error("edge");};
            if(shape=="chain")for(std::size_t i=1;i<count;++i)edge(i-1,i);
            if(shape=="diamond"&&count>2)for(std::size_t i=1;i+1<count;++i){edge(0,i);edge(i,count-1);}
            auto compiled=builder.Compile();if(!compiled)throw std::runtime_error("compile");
            for(auto iterations:{std::size_t{0},work}) {
                std::vector<std::uint64_t> values(count);
                std::uint64_t expected=0;for(std::size_t i=0;i<count;++i)expected+=Work(i,iterations);
                std::vector<TaskBinding> sequential;std::vector<ParallelTaskBinding> parallel;
                for(std::size_t i=0;i<count;++i){
                    TaskCallback callback=[&,i]{values[i]=Work(i,iterations);return Result<void>::Success();};
                    sequential.push_back({ids[i],{},callback,{}});
                    parallel.push_back({ids[i],{},[callback](std::stop_token){return callback();},{}});
                }
                auto verify=[&]{if(std::accumulate(values.begin(),values.end(),std::uint64_t{0})!=expected)
                    throw std::runtime_error("Checksum mismatch");};
                auto direct=Measure(repeats,[&]{for(auto id:compiled.Value().Order()){
                    auto result=sequential[id.index].execute();if(!result)throw std::runtime_error("callback");}verify();});
                auto row=[&](const char* executor,const char* trace,Stats stats,std::uint64_t events){
                    std::cout<<shape<<','<<iterations<<','<<executor<<','<<trace<<','<<count<<','<<workers<<','<<repeats<<','
                        <<stats.median<<','<<stats.p95<<','<<stats.median*1e6/count<<','
                        <<(stats.median>0?count*1000.0/stats.median:0)<<','
                        <<(stats.median-direct.median)*1e6/count<<','<<events<<','<<expected<<'\n';};
                row("direct","off",direct,0);
                for(bool tracing:{false,true}) {
                    diagnostics::Diagnostics diagnostics;diagnostics.SetMinimumLevel(diagnostics::Level::Debug);
                    auto sink=std::make_shared<Counter>();auto registration=diagnostics.Register(sink);
                    if(!registration)throw std::runtime_error("sink");
                    auto* context=tracing?&diagnostics:nullptr;
                    auto seq=Measure(repeats,[&]{auto result=SequentialExecutor{}.Run(compiled.Value(),sequential,context);
                        if(!result||!result.Value().Succeeded())throw std::runtime_error("sequential");verify();});
                    const auto expected_events=tracing?8*count*(repeats+1):0;
                    if(sink->count.load()!=expected_events)throw std::runtime_error("Sequential trace count mismatch");
                    row("sequential",tracing?"counting_sink":"off",seq,sink->count.load());
                    sink->count=0;
                    auto pool=Measure(repeats,[&]{auto result=ThreadPoolExecutor(workers).Run(compiled.Value(),parallel,{},context);
                        if(!result||!result.Value().Succeeded())throw std::runtime_error("pool");verify();});
                    if(sink->count.load()!=expected_events)throw std::runtime_error("Pool trace count mismatch");
                    row("pool",tracing?"counting_sink":"off",pool,sink->count.load());
                }
            }
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
