#include <art/diagnostics/Diagnostics.hpp>
#include <algorithm>
#include <atomic>
#include <limits>
#include <mutex>
#include <new>

namespace art::diagnostics {
namespace detail {
struct Entry {
    std::uint64_t id;
    std::shared_ptr<DiagnosticSink> sink;
};
struct State {
    std::mutex mutex;
    std::vector<Entry> sinks;
    std::atomic<std::size_t> sink_count{0};
    std::atomic<Level> minimum{Level::Info};
    std::uint64_t next_id = 1;
};
}
namespace {
// Suppress nested diagnostic emission on this thread, across contexts.
thread_local bool in_callback = false;
struct CallbackGuard {
    CallbackGuard() noexcept { in_callback = true; }
    ~CallbackGuard() { in_callback = false; }
};
}

SinkRegistration::SinkRegistration(SinkRegistration&& other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, 0)) {}
SinkRegistration& SinkRegistration::operator=(SinkRegistration&& other) noexcept {
    if (this != &other) {
        Reset();
        state_ = std::move(other.state_);
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}
SinkRegistration::~SinkRegistration() { Reset(); }
void SinkRegistration::Reset() noexcept {
    const auto id = std::exchange(id_, 0);
    if (id == 0) return;
    if (auto state = state_.lock()) {
        // Release the removed sink after unlocking: its destructor may log.
        std::shared_ptr<DiagnosticSink> removed;
        {
            std::lock_guard lock(state->mutex);
            auto it = std::find_if(state->sinks.begin(), state->sinks.end(),
                [id](const auto& entry) { return entry.id == id; });
            if (it != state->sinks.end()) {
                removed = std::move(it->sink);
                state->sinks.erase(it);
                state->sink_count.store(state->sinks.size(), std::memory_order_relaxed);
            }
        }
    }
    state_.reset();
}

Diagnostics::Diagnostics() : state_(std::make_shared<detail::State>()) {}
Result<SinkRegistration> Diagnostics::Register(std::shared_ptr<DiagnosticSink> sink) {
    if (!sink)
        return Result<SinkRegistration>::Failure(
            Error{ErrorCode::InvalidArgument, "Null diagnostic sink"});
    try {
        std::lock_guard lock(state_->mutex);
        if (state_->next_id == 0)
            return Result<SinkRegistration>::Failure(
                Error{ErrorCode::OutOfMemory, "Sink identities exhausted"});
        const auto id = state_->next_id;
        state_->sinks.push_back({id, std::move(sink)});
        state_->next_id = id == std::numeric_limits<std::uint64_t>::max() ? 0 : id + 1;
        state_->sink_count.store(state_->sinks.size(), std::memory_order_relaxed);
        return Result<SinkRegistration>::Success(SinkRegistration{state_, id});
    } catch (const std::bad_alloc&) {
        return Result<SinkRegistration>::Failure(
            Error{ErrorCode::OutOfMemory, "Sink registration allocation failed"});
    }
}
void Diagnostics::SetMinimumLevel(Level level) noexcept {
    state_->minimum.store(level, std::memory_order_relaxed);
}
bool Diagnostics::IsEnabled(Level level) const noexcept {
    const auto minimum = state_->minimum.load(std::memory_order_relaxed);
    return !in_callback && minimum != Level::Off && level != Level::Off
        && level >= minimum
        && state_->sink_count.load(std::memory_order_relaxed) != 0;
}
Result<EmissionReport> Diagnostics::Emit(const DiagnosticEvent& event) const {
    if (!IsEnabled(event.level))
        return Result<EmissionReport>::Success({0, 0, true});
    std::vector<std::shared_ptr<DiagnosticSink>> snapshot;
    try {
        std::lock_guard lock(state_->mutex);
        snapshot.reserve(state_->sinks.size());
        for (const auto& entry : state_->sinks) snapshot.push_back(entry.sink);
    } catch (const std::bad_alloc&) {
        return Result<EmissionReport>::Failure(
            Error{ErrorCode::OutOfMemory, "Diagnostic snapshot allocation failed"});
    }
    EmissionReport report{0, 0, snapshot.empty()};
    CallbackGuard guard;
    for (const auto& sink : snapshot) {
        try {
            sink->OnEvent(event);
            ++report.delivered;
        } catch (...) {
            ++report.failed; // One sink cannot prevent delivery to the others.
        }
    }
    return Result<EmissionReport>::Success(report);
}
Result<EmissionReport> Diagnostics::Log(Level level, std::string_view category,
    std::string_view message, std::uint64_t correlation_id) const {
    return EmitLazy(level, [&] {
        DiagnosticEvent event;
        event.category = category;
        event.message = message;
        event.correlation_id = correlation_id;
        return event;
    });
}

ScopedSpan::ScopedSpan(Diagnostics diagnostics, std::string_view category,
    std::string_view name, std::uint64_t correlation_id)
    : diagnostics_(std::move(diagnostics)) {
    if (!diagnostics_.IsEnabled(Level::Debug)) return;
    category_ = category;
    name_ = name;
    correlation_id_ = correlation_id;
    start_ = std::chrono::steady_clock::now();
    DiagnosticEvent event;
    event.level = Level::Debug;
    event.kind = EventKind::SpanBegin;
    event.category = category_;
    event.message = name_;
    event.correlation_id = correlation_id_;
    event.timestamp = start_;
    const auto result = diagnostics_.Emit(event);
    active_ = result && result.Value().delivered != 0;
}
ScopedSpan::~ScopedSpan() noexcept {
    if (!active_) return;
    try {
        const auto result = diagnostics_.EmitLazy(Level::Debug, [&] {
            DiagnosticEvent event;
            event.kind = EventKind::SpanEnd;
            event.category = category_;
            event.message = name_;
            event.correlation_id = correlation_id_;
            event.value = std::chrono::duration<double>(event.timestamp - start_).count();
            return event;
        });
        (void)result;
    } catch (...) { /* Instrumentation must not throw during unwinding. */ }
}
} // namespace art::diagnostics
