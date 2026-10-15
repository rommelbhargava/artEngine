#include <art/task-executors/ThreadPoolExecutor.hpp>
#include <art/diagnostics/Diagnostics.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <mutex>
#include <stdexcept>

using namespace art;
using namespace art::task;
namespace {
struct Sink : diagnostics::DiagnosticSink {
    std::mutex mutex;
    std::vector<diagnostics::DiagnosticEvent> events;
    void OnEvent(const diagnostics::DiagnosticEvent& event) override {
        std::lock_guard lock(mutex); events.push_back(event);
    }
};
struct ThrowingSink : diagnostics::DiagnosticSink {
    void OnEvent(const diagnostics::DiagnosticEvent&) override { throw std::runtime_error("sink"); }
};
std::string Field(const diagnostics::DiagnosticEvent& event, const std::string& name) {
    for (const auto& item : event.context) if (item.key == name) return item.value;
    return {};
}
auto Ok() { return Result<void>::Success(); }
}
TEST_CASE("Executor traces correlate states errors cleanup and repeated runs", "[trace]") {
    diagnostics::Diagnostics diagnostics;
    diagnostics.SetMinimumLevel(diagnostics::Level::Debug);
    auto sink=std::make_shared<Sink>();
    auto registration=diagnostics.Register(sink); REQUIRE(registration);
    TaskGraph builder;
    auto a=builder.AddTask("a").Value(), b=builder.AddTask("b").Value();
    REQUIRE(builder.AddDependency(a,b));auto graph=builder.Compile(); REQUIRE(graph);
    bool parallel=false;
    SECTION("sequential") {}
    SECTION("parallel") {parallel=true;}
    auto failure=[] {return Result<void>::Failure(Error(ErrorCode::InvalidArgument,
        "expected failure",{{"asset","17"}}));};
    for(int run=0;run<2;++run) {
        if(parallel) {
            std::array<ParallelTaskBinding,2> bindings{{
                {a,{},[&](std::stop_token){return failure();},failure},
                {b,{},[](std::stop_token){return Ok();},{}}}};
            auto report=ThreadPoolExecutor(2).Run(graph.Value(),bindings,{},&diagnostics);
            REQUIRE(report);REQUIRE_FALSE(report.Value().Succeeded());
        } else {
            std::array<TaskBinding,2> bindings{{{a,{},failure,failure},{b,{},Ok,{}}}};
            auto report=SequentialExecutor{}.Run(graph.Value(),bindings,&diagnostics);
            REQUIRE(report);REQUIRE_FALSE(report.Value().Succeeded());
        }
    }
    std::vector<std::uint64_t> runs;
    bool primary=false,cleanup=false,blocked=false;
    std::vector<std::string> states;
    for(const auto& event:sink->events) {
        REQUIRE(event.category=="task.execution");
        REQUIRE(event.correlation_id!=0);
        REQUIRE(Field(event,"task_domain")==std::to_string(a.domain));
        REQUIRE(Field(event,"task_generation")=="1");
        if(runs.empty()||runs.back()!=event.correlation_id)runs.push_back(event.correlation_id);
        if(event.correlation_id==sink->events.front().correlation_id &&
            Field(event,"task_index")==std::to_string(a.index) && event.message=="task.transition")
            states.push_back(Field(event,"state"));
        if(Field(event,"phase")=="execute" && Field(event,"error.asset")=="17") primary=true;
        if(event.message=="task.cleanup.end" && Field(event,"error_message")=="expected failure")cleanup=true;
        if(Field(event,"phase")=="dependency" && Field(event,"state")=="Cancelled")blocked=true;
    }
    REQUIRE(runs.size()==2); REQUIRE(runs[0]!=runs[1]);
    REQUIRE(states==std::vector<std::string>{"Created","Initialized","Ready","Running","Failed"});
    REQUIRE(primary);REQUIRE(cleanup);REQUIRE(blocked);
}
TEST_CASE("Tracing does not change results with filtering or failing sinks", "[trace]") {
    TaskGraph builder;auto id=builder.AddTask("a").Value();auto graph=builder.Compile();
    diagnostics::Diagnostics diagnostics;auto sink=std::make_shared<Sink>();
    auto registration=diagnostics.Register(sink);REQUIRE(registration);
    auto throwing=diagnostics.Register(std::make_shared<ThrowingSink>());REQUIRE(throwing);
    std::array<TaskBinding,1> bindings{{{id,{},Ok,{}}}};
    diagnostics.SetMinimumLevel(diagnostics::Level::Off);
    REQUIRE(SequentialExecutor{}.Run(graph.Value(),bindings,&diagnostics).Value().Succeeded());
    REQUIRE(sink->events.empty());
    diagnostics.SetMinimumLevel(diagnostics::Level::Debug);
    REQUIRE(SequentialExecutor{}.Run(graph.Value(),bindings,&diagnostics).Value().Succeeded());
    REQUIRE_FALSE(sink->events.empty());
}
TEST_CASE("Cancellation traces preserve cancellation phase and full task identity", "[trace]") {
    TaskGraph builder;auto id=builder.AddTask("a").Value();auto graph=builder.Compile();
    diagnostics::Diagnostics diagnostics;diagnostics.SetMinimumLevel(diagnostics::Level::Debug);
    auto sink=std::make_shared<Sink>();auto registration=diagnostics.Register(sink);REQUIRE(registration);
    std::stop_source stop;stop.request_stop();
    std::array<ParallelTaskBinding,1> bindings{{{id,{},[](std::stop_token){return Ok();},{}}}};
    auto report=ThreadPoolExecutor(1).Run(graph.Value(),bindings,stop.get_token(),&diagnostics);
    REQUIRE(report); REQUIRE(report.Value().tasks[0].state==TaskState::Cancelled);
    REQUIRE(sink->events.size()==2);
    REQUIRE(Field(sink->events.back(),"phase")=="cancellation");
    REQUIRE(Field(sink->events.back(),"task_index")==std::to_string(id.index));
}
