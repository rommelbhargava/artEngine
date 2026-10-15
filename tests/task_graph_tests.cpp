#include <art/task-core/TaskGraph.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <memory>
#include <vector>

using namespace art;
using namespace art::task;
namespace {
TaskId Add(TaskGraph& graph, const char* name) {
    auto result = graph.AddTask(name);
    REQUIRE(result);
    return result.Value();
}
std::vector<TaskId> Order(const CompiledTaskGraph& graph) {
    return {graph.Order().begin(), graph.Order().end()};
}
}
TEST_CASE("Empty and chain graphs compile", "[task]") {
    TaskGraph graph;
    auto empty = graph.Compile();
    REQUIRE(empty);
    REQUIRE(empty.Value().Nodes().empty());
    REQUIRE(empty.Value().Order().empty());
    auto a = Add(graph, "a");
    auto b = Add(graph, "b");
    auto c = Add(graph, "c");
    REQUIRE(graph.AddDependency(c, b));
    REQUIRE(graph.AddDependency(b, a));
    auto result = graph.Compile();
    REQUIRE(result);
    REQUIRE(Order(result.Value()) == std::vector<TaskId>{c, b, a});
    for (const auto& node : result.Value().Nodes())
        REQUIRE(node.initial_state == TaskState::Created);
}
TEST_CASE("Diamond and disconnected tasks have stable ready ordering", "[task]") {
    TaskGraph graph;
    auto a = Add(graph, "a");
    auto b = Add(graph, "b");
    auto c = Add(graph, "c");
    auto d = Add(graph, "d");
    auto e = Add(graph, "disconnected");
    REQUIRE(graph.AddDependency(c, d));
    REQUIRE(graph.AddDependency(a, c));
    REQUIRE(graph.AddDependency(b, d));
    REQUIRE(graph.AddDependency(a, b));
    REQUIRE(graph.AddDependency(a, b));
    for (int repeat = 0; repeat < 3; ++repeat) {
        auto result = graph.Compile();
        REQUIRE(result);
        REQUIRE(result.Value().Edges().size() == 4);
        REQUIRE(Order(result.Value()) == std::vector<TaskId>{a, b, c, d, e});
    }
}
TEST_CASE("Missing foreign and forged identities reject without mutation", "[task]") {
    TaskGraph graph, other;
    auto a = Add(graph, "a");
    auto foreign = Add(other, "foreign");
    std::vector<TaskId> invalid{{}, foreign, {a.domain, a.index, 2},
        {a.domain, 100, 1}};
    for (auto id : invalid) {
        REQUIRE_FALSE(graph.Contains(id));
        auto result = graph.AddDependency(a, id);
        REQUIRE_FALSE(result);
        REQUIRE(result.GetError().code == ErrorCode::NotFound);
        REQUIRE(result.GetError().context.size() == 3);
        REQUIRE_FALSE(graph.AddDependency(id, a));
    }
    REQUIRE(graph.Compile().Value().Edges().empty());
}
TEST_CASE("Cycles and self cycles report blocked identities", "[task]") {
    TaskGraph graph;
    auto a = Add(graph, "a");
    auto b = Add(graph, "b");
    auto c = Add(graph, "downstream");
    Add(graph, "independent");
    SECTION("self cycle") {
        REQUIRE(graph.AddDependency(a, a));
    }
    SECTION("multi node cycle with downstream task") {
        REQUIRE(graph.AddDependency(a, b));
        REQUIRE(graph.AddDependency(b, a));
        REQUIRE(graph.AddDependency(b, c));
    }
    auto result = graph.Compile();
    REQUIRE_FALSE(result);
    REQUIRE(result.GetError().code == ErrorCode::DependencyFailed);
    REQUIRE_FALSE(result.GetError().context.empty());
    REQUIRE(result.GetError().context.front().key == "blocked_task");
}
TEST_CASE("Snapshots survive builder edits and destruction", "[task]") {
    auto graph = std::make_unique<TaskGraph>();
    auto a = Add(*graph, "original");
    auto snapshot = graph->Compile();
    REQUIRE(snapshot);
    auto b = Add(*graph, "later");
    REQUIRE(graph->AddDependency(b, a));
    graph.reset();
    REQUIRE(snapshot.Value().Nodes().size() == 1);
    REQUIRE(snapshot.Value().Nodes()[0].name == "original");
    REQUIRE(snapshot.Value().Edges().empty());
    REQUIRE(Order(snapshot.Value()) == std::vector<TaskId>{a});
    TaskGraph replacement;
    REQUIRE_FALSE(replacement.Contains(a));
}
TEST_CASE("Long chains compile without recursive traversal", "[task]") {
    TaskGraph graph;
    auto previous = Add(graph, "root");
    for (int i = 0; i < 4096; ++i) {
        auto current = Add(graph, "next");
        REQUIRE(graph.AddDependency(previous, current));
        previous = current;
    }
    auto result = graph.Compile();
    REQUIRE(result);
    REQUIRE(result.Value().Order().size() == 4097);
    REQUIRE(result.Value().Order().back() == previous);
}
