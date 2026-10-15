#include <art/task-executors/SequentialExecutor.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <stdexcept>
#include <string>
#include <vector>
using namespace art;
using namespace art::task;
namespace {
auto Ok() { return Result<void>::Success(); }
auto Fail() { return Result<void>::Failure(Error(ErrorCode::InvalidArgument, "expected")); }
TaskId Add(TaskGraph& graph) { return graph.AddTask("task").Value(); }
}
TEST_CASE("Sequential execution orders lifecycle and reverse cleanup", "[executor]") {
    TaskGraph graph;
    auto a = Add(graph), b = Add(graph);
    REQUIRE(graph.AddDependency(b, a));
    auto compiled = graph.Compile();
    REQUIRE(compiled);
    std::vector<std::string> events;
    std::vector<TaskBinding> bindings;
    for (auto id : {a, b}) {
        const auto name = std::to_string(id.index);
        bindings.push_back({id,
            [&, name] { events.push_back("init" + name); return Ok(); },
            [&, name] { events.push_back("run" + name); return Ok(); },
            [&, name] { events.push_back("clean" + name); return Ok(); }});
    }
    SequentialExecutor executor;
    for (int run = 0; run < 2; ++run) {
        events.clear();
        auto result = executor.Run(compiled.Value(), bindings);
        REQUIRE(result);
        REQUIRE(result.Value().Succeeded());
        REQUIRE(events == std::vector<std::string>{
            "init1", "run1", "init0", "run0", "clean0", "clean1"});
    }
}
TEST_CASE("Task failures block transitive dependents but independent work continues", "[executor]") {
    TaskGraph graph;
    auto a = Add(graph), b = Add(graph), c = Add(graph), d = Add(graph);
    REQUIRE(graph.AddDependency(a, b));
    REQUIRE(graph.AddDependency(b, c));
    auto compiled = graph.Compile();
    int executed = 0, cleaned = 0, independent = 0;
    bool initialization_failure = false;
    SECTION("initialize failure") { initialization_failure = true; }
    SECTION("execute failure") {}
    std::array<TaskBinding, 4> bindings{{
        {a, [&] { return initialization_failure ? Fail() : Ok(); },
            [&] { ++executed; return Fail(); }, [&] { ++cleaned; return Ok(); }},
        {b, [] { FAIL("Blocked initialization ran"); return Ok(); }, [] { return Ok(); }, {}},
        {c, {}, [] { FAIL("Transitive dependent ran"); return Ok(); }, {}},
        {d, {}, [&] { ++independent; return Ok(); }, {}}
    }};
    auto result = SequentialExecutor{}.Run(compiled.Value(), bindings);
    REQUIRE(result);
    REQUIRE_FALSE(result.Value().Succeeded());
    REQUIRE(executed == (initialization_failure ? 0 : 1));
    REQUIRE(cleaned == (initialization_failure ? 0 : 1));
    REQUIRE(independent == 1);
    REQUIRE(result.Value().tasks[0].error->code == ErrorCode::InvalidArgument);
    REQUIRE(result.Value().tasks[0].failure_phase ==
        (initialization_failure ? FailurePhase::Initialize : FailurePhase::Execute));
    REQUIRE(result.Value().tasks[1].state == TaskState::Cancelled);
    REQUIRE(result.Value().tasks[2].failure_phase == FailurePhase::Dependency);
}
TEST_CASE("Callback exceptions and cleanup failures are contained", "[executor]") {
    TaskGraph graph;
    auto a = Add(graph), b = Add(graph);
    auto compiled = graph.Compile();
    int cleaned = 0;
    std::array<TaskBinding, 2> bindings{{
        {a, {}, []() -> Result<void> { throw std::runtime_error("boom"); },
            [&] { ++cleaned; return Fail(); }},
        {b, {}, [] { return Ok(); },
            [&]() -> Result<void> { ++cleaned; throw 7; }}
    }};
    auto result = SequentialExecutor{}.Run(compiled.Value(), bindings);
    REQUIRE(result);
    REQUIRE_FALSE(result.Value().Succeeded());
    REQUIRE(cleaned == 2);
    REQUIRE(result.Value().tasks[0].failure_phase == FailurePhase::Execute);
    REQUIRE(result.Value().tasks[0].cleanup_error);
    REQUIRE(result.Value().tasks[1].state == TaskState::Completed);
    REQUIRE(result.Value().tasks[1].cleanup_error);
}
TEST_CASE("Binding validation has no callback side effects", "[executor]") {
    TaskGraph graph, other;
    auto a = Add(graph), b = Add(graph), foreign = Add(other);
    auto compiled = graph.Compile();
    int calls = 0;
    auto callback = [&] { ++calls; return Ok(); };
    std::vector<TaskBinding> bindings{{a, callback, callback, callback},
                                     {b, callback, callback, callback}};
    SECTION("missing") { bindings.pop_back(); }
    SECTION("duplicate") { bindings[1].id = a; }
    SECTION("foreign") { bindings[1].id = foreign; }
    SECTION("no execute") { bindings[1].execute = {}; }
    SECTION("invalid") { bindings[1].id = {}; }
    auto result = SequentialExecutor{}.Run(compiled.Value(), bindings);
    REQUIRE_FALSE(result);
    REQUIRE(result.GetError().code == ErrorCode::InvalidArgument);
    REQUIRE(calls == 0);
}
TEST_CASE("Empty graph executes successfully", "[executor]") {
    TaskGraph graph;
    auto compiled = graph.Compile();
    auto result = SequentialExecutor{}.Run(compiled.Value(), {});
    REQUIRE(result);
    REQUIRE(result.Value().Succeeded());
    REQUIRE(result.Value().tasks.empty());
}

TEST_CASE("Throwing initialization skips execute and cleanup", "[executor]") {
    TaskGraph graph;
    auto a = Add(graph);
    auto compiled = graph.Compile();
    int calls = 0;
    std::array<TaskBinding, 1> bindings{{{a,
        []() -> Result<void> { throw 42; },
        [&] { ++calls; return Ok(); }, [&] { ++calls; return Ok(); }}}};
    auto result = SequentialExecutor{}.Run(compiled.Value(), bindings);
    REQUIRE(result);
    REQUIRE_FALSE(result.Value().Succeeded());
    REQUIRE(result.Value().tasks[0].failure_phase == FailurePhase::Initialize);
    REQUIRE(calls == 0);
}
TEST_CASE("Diamond waits for both prerequisites and retains their resources", "[executor]") {
    TaskGraph graph;
    auto a = Add(graph), b = Add(graph), c = Add(graph), d = Add(graph);
    REQUIRE(graph.AddDependency(a, b));
    REQUIRE(graph.AddDependency(a, c));
    REQUIRE(graph.AddDependency(b, d));
    REQUIRE(graph.AddDependency(c, d));
    auto compiled = graph.Compile();
    int value = 0;
    bool joined = false;
    std::array<TaskBinding, 4> bindings{{
        {a, {}, [&] { value = 1; return Ok(); }, [&] { value = 0; return Ok(); }},
        {b, {}, [&] { value += 2; return Ok(); }, {}},
        {c, {}, [&] { value += 4; return Ok(); }, {}},
        {d, {}, [&] { joined = value == 7; return Ok(); }, {}}
    }};
    auto result = SequentialExecutor{}.Run(compiled.Value(), bindings);
    REQUIRE(result);
    REQUIRE(result.Value().Succeeded());
    REQUIRE(joined);
    REQUIRE(value == 0);
}
