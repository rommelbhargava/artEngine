#include <catch2/catch_test_macros.hpp>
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
    REQUIRE((diagnostics.EmitLazy(Level::Info, builder).Value().filtered));
    REQUIRE((builds == 0)); // No sink: no event, timestamp, string or snapshot creation.
    REQUIRE((!diagnostics.Register(nullptr)));
    auto sink = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(sink).Value();
    REQUIRE((diagnostics.EmitLazy(Level::Debug, builder).Value().filtered));
    REQUIRE((builds == 0));
    auto report = diagnostics.Log(Level::Warning, "task", "failed", 42).Value();
    REQUIRE((report.delivered == 1 && report.failed == 0 && !report.filtered));
    REQUIRE((sink->events[0].category == "task"));
    REQUIRE((sink->events[0].message == "failed"));
    REQUIRE((sink->events[0].correlation_id == 42));
    REQUIRE((sink->events[0].level == Level::Warning));
    diagnostics.SetMinimumLevel(Level::Off);
    REQUIRE((diagnostics.EmitLazy(Level::Fatal, builder).Value().filtered));
    REQUIRE((diagnostics.EmitLazy(Level::Off, builder).Value().filtered));
    REQUIRE((builds == 0));
    diagnostics.SetMinimumLevel(Level::Trace);
    REQUIRE((diagnostics.EmitLazy(Level::Trace, builder).Value().delivered == 1));
    REQUIRE((builds == 1));
    auto allocation_failure = diagnostics.EmitLazy(Level::Info,
        []() -> DiagnosticEvent { throw std::bad_alloc{}; });
    REQUIRE((!allocation_failure));
    REQUIRE((allocation_failure.GetError().code == art::ErrorCode::OutOfMemory));
    DiagnosticEvent counter;
    counter.kind = EventKind::Counter;
    counter.value = 1024;
    counter.context = {{"resource_id", "heap-7"}};
    REQUIRE((diagnostics.Emit(counter).Value().delivered == 1));
    REQUIRE((sink->events.back().kind == EventKind::Counter));
    REQUIRE((sink->events.back().value == 1024));
    REQUIRE((sink->events.back().context[0].value == "heap-7"));
    token.Reset();
    token.Reset();
    REQUIRE((!diagnostics.IsEnabled(Level::Info)));
}
void RegistrationLifetime() {
    Diagnostics diagnostics;
    auto first = std::make_shared<RecordingSink>();
    auto second = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(first).Value();
    SinkRegistration moved(std::move(token));
    REQUIRE((!token && moved));
    auto replacement = diagnostics.Register(second).Value();
    replacement = std::move(moved); // Unregister the prior second sink.
    REQUIRE((!moved && replacement));
    REQUIRE((diagnostics.Log(Level::Info, "test", "one").Value().delivered == 1));
    REQUIRE((first->events.size() == 1 && second->events.empty()));
    replacement.Reset();
    REQUIRE((diagnostics.Log(Level::Info, "test", "none").Value().filtered));
    SinkRegistration expired;
    {
        Diagnostics temporary;
        expired = temporary.Register(first).Value();
    }
    expired.Reset(); // Context may be destroyed before its token.
    REQUIRE((!expired));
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
    REQUIRE((bad_reports.load() == 0));
    REQUIRE((sink->events.size() == 8000));
    std::vector<bool> seen(8000, false);
    for (const auto& event : sink->events) {
        REQUIRE((event.correlation_id < seen.size()));
        if (event.correlation_id < seen.size()) {
            REQUIRE((!seen[event.correlation_id]));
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
    CHECK((!weak.expired()));
    CHECK((diagnostics.Log(Level::Info, "lifetime", "next").Value().filtered));
    release.count_down();
    emitter.join();
    REQUIRE((delivered == 1 && weak.expired()));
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
    REQUIRE((report.delivered == 2 && report.failed == 1));
    REQUIRE((nested_deliveries == 0 && !self));
    REQUIRE((recording->events.size() == 1));
    REQUIRE((diagnostics.Log(Level::Info, "test", "after").Value().delivered == 1));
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
        CHECK((diagnostics.Log(Level::Info, "register", "event").Value().delivered >= 1));
    modifier.join();
    REQUIRE((stable->events.size() == 1000));
}
void SpansAndAssertions() {
    Diagnostics diagnostics;
    auto sink = std::make_shared<RecordingSink>();
    auto token = diagnostics.Register(sink).Value();
    {
        ScopedSpan disabled(diagnostics, "test", "disabled");
    }
    REQUIRE((sink->events.empty()));
    diagnostics.SetMinimumLevel(Level::Debug);
    {
        ScopedSpan span(diagnostics, "test", "work", 7);
    }
    REQUIRE((sink->events.size() == 2));
    REQUIRE((sink->events[0].kind == EventKind::SpanBegin));
    REQUIRE((sink->events[1].kind == EventKind::SpanEnd));
    REQUIRE((sink->events[1].correlation_id == 7));
    REQUIRE((sink->events[1].value >= 0));
    REQUIRE((sink->events[1].timestamp >= sink->events[0].timestamp));
    int evaluations = 0;
    REQUIRE((ART_VERIFY(++evaluations == 1)));
    REQUIRE((evaluations == 1));
    ART_ASSERT(evaluations == 1);
#ifdef NDEBUG
    REQUIRE((!ART_VERIFY(false)));
#endif
}
}
TEST_CASE("Diagnostics filtering and structured fields", "[headless][diagnostics]") { BasicAndFiltering(); }
TEST_CASE("Sink registration token lifetime", "[headless][diagnostics]") { RegistrationLifetime(); }
TEST_CASE("Concurrent emissions preserve every event", "[headless][diagnostics]") { ConcurrentEmission(); }
TEST_CASE("Unregister retains in-flight sink", "[headless][diagnostics]") { InFlightLifetime(); }
TEST_CASE("Sink failure self-removal and recursion", "[headless][diagnostics]") { CallbackBehavior(); }
TEST_CASE("Registration concurrent with emission", "[headless][diagnostics]") { ConcurrentRegistration(); }
TEST_CASE("Instrumentation and assertion helpers", "[headless][diagnostics]") { SpansAndAssertions(); }
