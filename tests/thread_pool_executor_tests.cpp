#include <art/task-executors/ThreadPoolExecutor.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <atomic>
#include <barrier>
#include <future>
#include <latch>
#include <stdexcept>
#include <thread>
using namespace art;
using namespace art::task;
namespace {
auto Ok() { return Result<void>::Success(); }
auto Fail() { return Result<void>::Failure(Error(ErrorCode::InvalidArgument, "expected")); }
TaskId Add(TaskGraph& g) { return g.AddTask("task").Value(); }
}
TEST_CASE("Pool executes independent tasks concurrently before their dependent", "[pool]") {
    TaskGraph g;
    auto a = Add(g), b = Add(g), c = Add(g);
    REQUIRE(g.AddDependency(a,c)); REQUIRE(g.AddDependency(b,c));
    auto graph = g.Compile();
    std::barrier rendezvous(2);
    std::atomic<int> completed{0}, active{0}, peak{0};
    bool ordered = false;
    auto work = [&](std::stop_token) {
        int current = ++active;
        int old = peak.load();
        while (old < current && !peak.compare_exchange_weak(old,current)) {}
        rendezvous.arrive_and_wait();
        ++completed; --active; return Ok();
    };
    std::array<ParallelTaskBinding,3> bindings{{
        {a,{},work,{}},{b,{},work,{}},
        {c,{},[&](std::stop_token) { ordered = completed == 2; return Ok(); },{}}
    }};
    auto result = ThreadPoolExecutor(2).Run(graph.Value(),bindings);
    REQUIRE(result); REQUIRE(result.Value().Succeeded());
    REQUIRE(ordered); REQUIRE(peak == 2); REQUIRE(active == 0);
}
TEST_CASE("Pool failure blocks dependents while independent work and cleanup continue", "[pool]") {
    TaskGraph g;
    auto a=Add(g), b=Add(g), c=Add(g), d=Add(g);
    REQUIRE(g.AddDependency(a,b)); REQUIRE(g.AddDependency(b,c));
    auto graph=g.Compile();
    std::atomic<int> blocked_calls{0}, cleaned{0}, independent{0};
    bool init_failure = false;
    SECTION("initialize fails") { init_failure = true; }
    SECTION("execute throws") {}
    std::array<ParallelTaskBinding,4> bindings{{
        {a,[&](std::stop_token) { return init_failure ? Fail() : Ok(); },
            [](std::stop_token)->Result<void>{throw std::runtime_error("boom");},
            [&]{++cleaned; return Fail();}},
        {b,{},[&](std::stop_token){++blocked_calls;return Ok();},{}},
        {c,{},[&](std::stop_token){++blocked_calls;return Ok();},{}},
        {d,{},[&](std::stop_token){++independent;return Ok();},
            [&]()->Result<void>{++cleaned;throw 42;}}
    }};
    auto result=ThreadPoolExecutor(3).Run(graph.Value(),bindings);
    REQUIRE(result); REQUIRE_FALSE(result.Value().Succeeded());
    REQUIRE(blocked_calls==0); REQUIRE(independent==1);
    REQUIRE(cleaned==(init_failure?1:2));
    REQUIRE(result.Value().tasks[2].failure_phase==FailurePhase::Dependency);
    REQUIRE(result.Value().tasks[3].cleanup_error);
}
TEST_CASE("Pool cancellation before start or after initialization skips execution", "[pool]") {
    TaskGraph g; auto a=Add(g); auto graph=g.Compile();
    std::stop_source stop;
    int inits=0, runs=0, cleans=0;
    bool before=false;
    SECTION("pre cancelled") { before=true; stop.request_stop(); }
    SECTION("cancel from initialization") {}
    std::array<ParallelTaskBinding,1> bindings{{{a,
        [&](std::stop_token){++inits;stop.request_stop();return Ok();},
        [&](std::stop_token){++runs;return Ok();},
        [&]{++cleans;return Ok();}}}};
    auto result=ThreadPoolExecutor(2).Run(graph.Value(),bindings,stop.get_token());
    REQUIRE(result); REQUIRE(result.Value().tasks[0].state==TaskState::Cancelled);
    REQUIRE(result.Value().tasks[0].error->code==ErrorCode::Cancelled);
    REQUIRE(runs==0); REQUIRE(inits==(before?0:1)); REQUIRE(cleans==(before?0:1));
}
TEST_CASE("External stop reaches active callback and pending tasks", "[pool]") {
    TaskGraph g; auto a=Add(g), b=Add(g); auto graph=g.Compile();
    std::stop_source stop;
    std::latch entered(1);
    std::atomic<int> calls{0},cleaned{0};
    std::array<ParallelTaskBinding,2> bindings{{
        {a,{},[&](std::stop_token token){
            entered.count_down();
            while(!token.stop_requested()) std::this_thread::yield();
            return Result<void>::Failure(Error(ErrorCode::Cancelled,"cooperative stop"));
        },[&]{++cleaned;return Ok();}},
        {b,{},[&](std::stop_token){++calls;return Ok();},{}}
    }};
    auto future=std::async(std::launch::async,[&]{
        return ThreadPoolExecutor(1).Run(graph.Value(),bindings,stop.get_token());
    });
    entered.wait(); stop.request_stop();
    auto result=future.get();
    REQUIRE(result); REQUIRE(cleaned==1); REQUIRE(calls==0);
    REQUIRE(result.Value().tasks[0].state==TaskState::Cancelled);
    REQUIRE(result.Value().tasks[1].state==TaskState::Cancelled);
}
TEST_CASE("Run waits for noncooperative work then cleans on caller thread", "[pool]") {
    TaskGraph g; auto a=Add(g); auto graph=g.Compile();
    std::latch entered(1), release(1);
    std::stop_source stop;
    std::thread::id caller, cleaner;
    std::array<ParallelTaskBinding,1> bindings{{{a,{},
        [&](std::stop_token){entered.count_down();release.wait();return Ok();},
        [&]{cleaner=std::this_thread::get_id();return Ok();}}}};
    auto future=std::async(std::launch::async,[&]{
        caller=std::this_thread::get_id();
        return ThreadPoolExecutor(1).Run(graph.Value(),bindings,stop.get_token());
    });
    entered.wait(); stop.request_stop();
    CHECK(future.wait_for(std::chrono::milliseconds(20))==std::future_status::timeout);
    release.count_down();
    auto result=future.get();
    REQUIRE(result); REQUIRE(result.Value().Succeeded()); REQUIRE(caller==cleaner);
}
TEST_CASE("Pool validates bindings and handles empty graphs", "[pool]") {
    TaskGraph g; auto empty=g.Compile();
    REQUIRE(ThreadPoolExecutor(2).Run(empty.Value(),{}).Value().Succeeded());
    REQUIRE_FALSE(ThreadPoolExecutor(0).Run(empty.Value(),{}));
    auto a=Add(g); auto graph=g.Compile();
    int calls=0;
    std::array<ParallelTaskBinding,1> bindings{{{a,{},[&](std::stop_token){++calls;return Ok();},{}}}};
    SECTION("missing"){ REQUIRE_FALSE(ThreadPoolExecutor(1).Run(graph.Value(),{})); }
    SECTION("invalid identity"){bindings[0].id={};REQUIRE_FALSE(ThreadPoolExecutor(1).Run(graph.Value(),bindings));}
    SECTION("missing execute"){bindings[0].execute={};REQUIRE_FALSE(ThreadPoolExecutor(1).Run(graph.Value(),bindings));}
    REQUIRE(calls==0);
}
TEST_CASE("Pool cleans dependents before prerequisite and supports repeated runs", "[pool]") {
    TaskGraph g;auto a=Add(g), b=Add(g);REQUIRE(g.AddDependency(a,b));auto graph=g.Compile();
    std::vector<int> clean;
    std::array<ParallelTaskBinding,2> bindings{{
        {a,{},[](std::stop_token){return Ok();},[&]{clean.push_back(1);return Ok();}},
        {b,{},[](std::stop_token){return Ok();},[&]{clean.push_back(2);return Ok();}}
    }};
    ThreadPoolExecutor executor(2);
    for(int i=0;i<10;++i){clean.clear();auto result=executor.Run(graph.Value(),bindings);
        REQUIRE(result);REQUIRE(result.Value().Succeeded());REQUIRE(clean==std::vector<int>{2,1});}
}
