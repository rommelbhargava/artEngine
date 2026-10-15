#include <art/task-core/TaskGraph.hpp>
#include <art/core/Result.hpp>
#include <art/diagnostics/Diagnostics.hpp>
#include <memory>

namespace {
class Sink final : public art::diagnostics::DiagnosticSink {
public:
    int count = 0;
    void OnEvent(const art::diagnostics::DiagnosticEvent&) override { ++count; }
};
}
int main() {
    art::task::TaskGraph graph;
    auto first = graph.AddTask("prepare");
    auto second = graph.AddTask("consume");
    if (!first || !second) return 2;
    if (!graph.AddDependency(first.Value(), second.Value())) return 3;
    auto compiled = graph.Compile();
    if (!compiled || compiled.Value().Order().size() != 2 ||
        compiled.Value().Order()[0] != first.Value()) return 4;
    art::diagnostics::Diagnostics diagnostics;
    auto sink = std::make_shared<Sink>();
    auto registration = diagnostics.Register(sink);
    if (!registration) return 1;
    auto result = diagnostics.Log(art::diagnostics::Level::Info,
        "standalone", "Task target closure is independently consumable");
    return result && result.Value().delivered == 1 && sink->count == 1 ? 0 : 1;
}
