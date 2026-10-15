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
    art::diagnostics::Diagnostics diagnostics;
    auto sink = std::make_shared<Sink>();
    auto registration = diagnostics.Register(sink);
    if (!registration) return 1;
    auto result = diagnostics.Log(art::diagnostics::Level::Info,
        "standalone", "Task target closure is independently consumable");
    return result && result.Value().delivered == 1 && sink->count == 1 ? 0 : 1;
}
