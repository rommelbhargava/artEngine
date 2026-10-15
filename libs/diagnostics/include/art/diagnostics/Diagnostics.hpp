#pragma once

#include <art/core/Result.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace art::diagnostics {
enum class Level : std::uint8_t { Trace, Debug, Info, Warning, Error, Fatal, Off };
enum class EventKind : std::uint8_t { Log, Counter, SpanBegin, SpanEnd };

struct DiagnosticEvent {
    Level level = Level::Info;
    EventKind kind = EventKind::Log;
    std::string category;
    std::string message;
    std::uint64_t correlation_id = 0;
    double value = 0; // Counter value or span duration in seconds.
    std::chrono::steady_clock::time_point timestamp =
        std::chrono::steady_clock::now();
    std::vector<ErrorContext> context;
};

class DiagnosticSink {
public:
    virtual ~DiagnosticSink() = default;
    // Concurrent Emit calls may call this concurrently. Copy anything retained.
    virtual void OnEvent(const DiagnosticEvent& event) = 0;
};

struct EmissionReport {
    std::size_t delivered = 0;
    std::size_t failed = 0;
    bool filtered = false;
};

namespace detail { struct State; }

class [[nodiscard]] SinkRegistration {
public:
    SinkRegistration() noexcept = default;
    SinkRegistration(const SinkRegistration&) = delete;
    SinkRegistration& operator=(const SinkRegistration&) = delete;
    SinkRegistration(SinkRegistration&& other) noexcept;
    SinkRegistration& operator=(SinkRegistration&& other) noexcept;
    ~SinkRegistration();
    // Does not wait for snapshots/callbacks already in progress.
    void Reset() noexcept;
    [[nodiscard]] explicit operator bool() const noexcept { return id_ != 0; }
private:
    friend class Diagnostics;
    SinkRegistration(std::weak_ptr<detail::State> state, std::uint64_t id) noexcept
        : state_(std::move(state)), id_(id) {}
    std::weak_ptr<detail::State> state_;
    std::uint64_t id_ = 0;
};

// Copies share one context; there is no global logging context.
class Diagnostics {
public:
    Diagnostics();
    [[nodiscard]] Result<SinkRegistration> Register(
        std::shared_ptr<DiagnosticSink> sink);
    void SetMinimumLevel(Level level) noexcept;
    [[nodiscard]] bool IsEnabled(Level level) const noexcept;
    [[nodiscard]] Result<EmissionReport> Emit(const DiagnosticEvent& event) const;
    [[nodiscard]] Result<EmissionReport> Log(Level level,
        std::string_view category, std::string_view message,
        std::uint64_t correlation_id = 0) const;

    template <class Builder>
    [[nodiscard]] Result<EmissionReport> EmitLazy(Level level, Builder&& builder) const {
        if (!IsEnabled(level))
            return Result<EmissionReport>::Success({0, 0, true});
        try {
            auto event = std::forward<Builder>(builder)();
            event.level = level;
            return Emit(event);
        } catch (const std::bad_alloc&) {
            return Result<EmissionReport>::Failure(
                Error{ErrorCode::OutOfMemory, "Diagnostic allocation failed"});
        }
    }
private:
    std::shared_ptr<detail::State> state_;
};

// Optional RAII instrumentation. It keeps the diagnostic context alive.
// Sink failures are counted by Emit; this best-effort helper discards reports.
class ScopedSpan {
public:
    ScopedSpan(Diagnostics diagnostics, std::string_view category,
               std::string_view name, std::uint64_t correlation_id = 0);
    ScopedSpan(const ScopedSpan&) = delete;
    ScopedSpan& operator=(const ScopedSpan&) = delete;
    ~ScopedSpan() noexcept;
private:
    Diagnostics diagnostics_;
    std::string category_;
    std::string name_;
    std::uint64_t correlation_id_ = 0;
    std::chrono::steady_clock::time_point start_{};
    bool active_ = false;
};
} // namespace art::diagnostics
