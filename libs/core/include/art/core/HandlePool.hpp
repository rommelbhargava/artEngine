#pragma once

#include <art/core/Handle.hpp>
#include <art/core/Result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace art {
// Single owner; externally synchronized. Generation may be narrowed to exercise
// retirement or trade slot metadata space; public handles always use uint32_t.
template <class T, std::unsigned_integral Generation = std::uint32_t>
class HandlePool {
    static_assert(!std::same_as<Generation, bool>);
    static_assert(sizeof(Generation) <= sizeof(std::uint32_t));
    static_assert(std::is_nothrow_destructible_v<T>);
    static constexpr auto no_slot = Handle<T>::invalid_index;
    struct Slot {
        std::unique_ptr<T> object;
        Generation generation = 1;
        std::uint32_t next_free = no_slot;
    };
public:
    HandlePool() noexcept : domain_(detail::AllocateHandleDomain()) {}
    HandlePool(const HandlePool&) = delete;
    HandlePool& operator=(const HandlePool&) = delete;

    HandlePool(HandlePool&& other) noexcept
        : slots_(std::move(other.slots_)),
          domain_(std::exchange(other.domain_, 0)),
          free_head_(std::exchange(other.free_head_, no_slot)),
          live_count_(std::exchange(other.live_count_, 0)) {
        other.slots_.clear();
    }
    HandlePool& operator=(HandlePool&& other) noexcept {
        if (this != &other) {
            slots_ = std::move(other.slots_);
            domain_ = std::exchange(other.domain_, 0);
            free_head_ = std::exchange(other.free_head_, no_slot);
            live_count_ = std::exchange(other.live_count_, 0);
            other.slots_.clear();
        }
        return *this;
    }

    template <class... Args>
    [[nodiscard]] Result<Handle<T>> Emplace(Args&&... args) {
        if (domain_ == 0) domain_ = detail::AllocateHandleDomain();
        if (domain_ == 0)
            return Result<Handle<T>>::Failure(
                Error{ErrorCode::OutOfMemory, "Handle domains exhausted"});
        if (free_head_ == no_slot && slots_.size() >= no_slot)
            return Result<Handle<T>>::Failure(
                Error{ErrorCode::OutOfMemory, "Handle slots exhausted"});
        try {
            // Construct before changing the free list; failure leaves it intact.
            auto object = std::make_unique<T>(std::forward<Args>(args)...);
            std::uint32_t index;
            if (free_head_ != no_slot) {
                index = free_head_;
                auto& slot = slots_[index];
                free_head_ = slot.next_free;
                slot.next_free = no_slot;
                slot.object = std::move(object);
            } else {
                index = static_cast<std::uint32_t>(slots_.size());
                slots_.push_back(Slot{std::move(object)});
            }
            ++live_count_;
            return Result<Handle<T>>::Success(
                Handle<T>{domain_, index,
                    static_cast<std::uint32_t>(slots_[index].generation)});
        } catch (const std::bad_alloc&) {
            return Result<Handle<T>>::Failure(
                Error{ErrorCode::OutOfMemory, "Pool allocation failed"});
        }
    }

    [[nodiscard]] bool Contains(Handle<T> handle) const noexcept {
        return handle.domain == domain_ && static_cast<bool>(handle)
            && handle.index < slots_.size()
            && slots_[handle.index].object != nullptr
            && handle.generation == slots_[handle.index].generation;
    }
    [[nodiscard]] Result<T*> Get(Handle<T> handle) {
        if (!Contains(handle)) return Result<T*>::Failure(InvalidHandle());
        return Result<T*>::Success(slots_[handle.index].object.get());
    }
    [[nodiscard]] Result<const T*> Get(Handle<T> handle) const {
        if (!Contains(handle)) return Result<const T*>::Failure(InvalidHandle());
        return Result<const T*>::Success(slots_[handle.index].object.get());
    }
    [[nodiscard]] Result<void> Erase(Handle<T> handle) {
        if (!Contains(handle)) return Result<void>::Failure(InvalidHandle());
        auto& slot = slots_[handle.index];
        slot.object.reset();
        --live_count_;
        if (slot.generation != std::numeric_limits<Generation>::max()) {
            ++slot.generation;
            slot.next_free = free_head_;
            free_head_ = handle.index;
        }
        // At maximum generation, retire the empty slot permanently.
        return Result<void>::Success();
    }
    [[nodiscard]] std::size_t Size() const noexcept { return live_count_; }
private:
    static Error InvalidHandle() {
        return Error{ErrorCode::NotFound, "Invalid, stale or foreign handle"};
    }
    std::vector<Slot> slots_;
    std::uint64_t domain_;
    std::uint32_t free_head_ = no_slot;
    std::size_t live_count_ = 0;
};
} // namespace art
