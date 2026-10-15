#include <art/diagnostics/Assert.hpp>
#include <art/diagnostics/Diagnostics.hpp>
#include <atomic>
#include <functional>
#include <iostream>
#include <latch>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace art::diagnostics;
namespace {
int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    ++failures; } } while (false)

struct RecordingSink final : DiagnosticSink {
    std::mutex mutex;
    std::vector<DiagnosticEvent> events;
    void OnEvent(const DiagnosticEvent& event) override {
        std::lock_guard lock(mutex);
        events.push_back(event);
    }
};
struct FunctionSink final : DiagnosticSink {
    std::function<void(const DiagnosticEvent&)> callback;
    explicit FunctionSink(std::function<void(const DiagnosticEvent&)> value)
        : callback(std::move(value)) {}
    void OnEvent(const DiagnosticEvent& event) override { callback(event); }
};
void BasicAndFiltering() {
    Diagnostics diagnostics;
    int builds = 0;
    auto builder = [&] { ++builds; return DiagnosticEvent{}; };
    CHECK(diagnostics.EmitLazy(Level::Info, builder).Value().filtered);
    CHECK(builds == 0); // No sink: no event, timestamp, string or snapshot creation.
    CHECK(!diagnostics.Register(nullptr));
    auto sink = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(sink).Value();
    CHECK(diagnostics.EmitLazy(Level::Debug, builder).Value().filtered);
    CHECK(builds == 0);
    auto report = diagnostics.Log(Level::Warning, "task", "failed", 42).Value();
    CHECK(report.delivered == 1 && report.failed == 0 && !report.filtered);
    CHECK(sink->events[0].category == "task");
    CHECK(sink->events[0].message == "failed");
    CHECK(sink->events[0].correlation_id == 42);
    CHECK(sink->events[0].level == Level::Warning);
    diagnostics.SetMinimumLevel(Level::Off);
    CHECK(diagnostics.EmitLazy(Level::Fatal, builder).Value().filtered);
    CHECK(diagnostics.EmitLazy(Level::Off, builder).Value().filtered);
    CHECK(builds == 0);
    diagnostics.SetMinimumLevel(Level::Trace);
    CHECK(diagnostics.EmitLazy(Level::Trace, builder).Value().delivered == 1);
    CHECK(builds == 1);
    auto allocation_failure = diagnostics.EmitLazy(Level::Info,
        []() -> DiagnosticEvent { throw std::bad_alloc{}; });
    CHECK(!allocation_failure);
    CHECK(allocation_failure.GetError().code == art::ErrorCode::OutOfMemory);
    DiagnosticEvent counter;
    counter.kind = EventKind::Counter;
    counter.value = 1024;
    counter.context = {{"resource_id", "heap-7"}};
    CHECK(diagnostics.Emit(counter).Value().delivered == 1);
    CHECK(sink->events.back().kind == EventKind::Counter);
    CHECK(sink->events.back().value == 1024);
    CHECK(sink->events.back().context[0].value == "heap-7");
    token.Reset();
    token.Reset();
    CHECK(!diagnostics.IsEnabled(Level::Info));
}
void RegistrationLifetime() {
    Diagnostics diagnostics;
    auto first = std::make_shared<RecordingSink>();
    auto second = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(first).Value();
    SinkRegistration moved(std::move(token));
    CHECK(!token && moved);
    auto replacement = diagnostics.Register(second).Value();
    replacement = std::move(moved); // Unregister the prior second sink.
    CHECK(!moved && replacement);
    CHECK(diagnostics.Log(Level::Info, "test", "one").Value().delivered == 1);
    CHECK(first->events.size() == 1 && second->events.empty());
    replacement.Reset();
    CHECK(diagnostics.Log(Level::Info, "test", "none").Value().filtered);
    SinkRegistration expired;
    {
        Diagnostics temporary;
        expired = temporary.Register(first).Value();
    }
    expired.Reset(); // Context may be destroyed before its token.
    CHECK(!expired);
}
void ConcurrentEmission() {
    Diagnostics diagnostics;
    auto sink = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(sink).Value();
    std::atomic<int> bad_reports{0};
    std::latch start{1};
    std::vector<std::thread> workers;
    for (int worker = 0; worker < 8; ++worker) {
        workers.emplace_back([&, worker] {
            start.wait();
            for (int i = 0; i < 1000; ++i) {
                const auto result = diagnostics.Log(Level::Info, "parallel", "event",
                    static_cast<std::uint64_t>(worker * 1000 + i));
                if (!result || result.Value().delivered != 1) ++bad_reports;
            }
        });
    }
    start.count_down();
    for (auto& worker : workers) worker.join();
    CHECK(bad_reports.load() == 0);
    CHECK(sink->events.size() == 8000);
    std::vector<bool> seen(8000, false);
    for (const auto& event : sink->events) {
        CHECK(event.correlation_id < seen.size());
        if (event.correlation_id < seen.size()) {
            CHECK(!seen[event.correlation_id]);
            seen[event.correlation_id] = true;
        }
    }
}
void InFlightLifetime() {
    Diagnostics diagnostics;
    std::latch entered{1}, release{1};
    auto sink = std::make_shared<FunctionSink>([&](const auto&) {
        entered.count_down();
        release.wait();
    });
    std::weak_ptr<DiagnosticSink> weak = sink;
    auto token = diagnostics.Register(sink).Value();
    sink.reset();
    std::atomic<int> delivered{0};
    std::thread emitter([&] {
        delivered = static_cast<int>(
            diagnostics.Log(Level::Info, "lifetime", "event").Value().delivered);
    });
    entered.wait();
    token.Reset(); // Must return without waiting for the blocked callback.
    CHECK(!weak.expired());
    CHECK(diagnostics.Log(Level::Info, "lifetime", "next").Value().filtered);
    release.count_down();
    emitter.join();
    CHECK(delivered == 1 && weak.expired());
}
void CallbackBehavior() {
    Diagnostics diagnostics;
    SinkRegistration self;
    std::atomic<int> nested_deliveries{-1};
    auto sink = std::make_shared<FunctionSink>([&](const auto&) {
        self.Reset();
        auto nested = diagnostics.Log(Level::Info, "recursive", "suppressed");
        nested_deliveries = static_cast<int>(nested.Value().delivered);
    });
    self = diagnostics.Register(sink).Value();
    auto throwing = std::make_shared<FunctionSink>([](const auto&) {
        throw std::runtime_error("sink failed");
    });
    auto failure_token = diagnostics.Register(throwing).Value();
    auto recording = std::make_shared<RecordingSink>();
    auto recording_token = diagnostics.Register(recording).Value();
    auto report = diagnostics.Log(Level::Info, "test", "outer").Value();
    CHECK(report.delivered == 2 && report.failed == 1);
    CHECK(nested_deliveries == 0 && !self);
    CHECK(recording->events.size() == 1);
    CHECK(diagnostics.Log(Level::Info, "test", "after").Value().delivered == 1);
}
void ConcurrentRegistration() {
    Diagnostics diagnostics;
    auto stable = std::make_shared<RecordingSink>();
    auto stable_token = diagnostics.Register(stable).Value();
    auto transient = std::make_shared<FunctionSink>([](const auto&) {});
    std::latch start{1};
    std::thread modifier([&] {
        start.wait();
        for (int i = 0; i < 1000; ++i) {
            auto token = diagnostics.Register(transient).Value();
        }
    });
    start.count_down();
    for (int i = 0; i < 1000; ++i)
        CHECK(diagnostics.Log(Level::Info, "register", "event").Value().delivered >= 1);
    modifier.join();
    CHECK(stable->events.size() == 1000);
}
void SpansAndAssertions() {
    Diagnostics diagnostics;
    auto sink = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(sink).Value();
    {
        ScopedSpan disabled(diagnostics, "test", "disabled");
    }
    CHECK(sink->events.empty());
    diagnostics.SetMinimumLevel(Level::Debug);
    {
        ScopedSpan span(diagnostics, "test", "work", 7);
    }
    CHECK(sink->events.size() == 2);
    CHECK(sink->events[0].kind == EventKind::SpanBegin);
    CHECK(sink->events[1].kind == EventKind::SpanEnd);
    CHECK(sink->events[1].correlation_id == 7);
    CHECK(sink->events[1].value >= 0);
    CHECK(sink->events[1].timestamp >= sink->events[0].timestamp);
    int evaluations = 0;
    CHECK(ART_VERIFY(++evaluations == 1));
    CHECK(evaluations == 1);
    ART_ASSERT(evaluations == 1);
#ifdef NDEBUG
    CHECK(!ART_VERIFY(false));
#endif
}
}
int main() {
    BasicAndFiltering();
    RegistrationLifetime();
    ConcurrentEmission();
    InFlightLifetime();
    CallbackBehavior();
    ConcurrentRegistration();
    SpansAndAssertions();
    return failures == 0 ? 0 : 1;
}
