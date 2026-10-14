#include <art/core/HandlePool.hpp>
#include <art/core/Result.hpp>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {
int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    ++failures; } } while (false)

struct Item {
    inline static int live = 0;
    int value;
    explicit Item(int v) : value(v) { ++live; }
    ~Item() noexcept { --live; }
};
struct ConstructorFailure {
    inline static bool fail = false;
    explicit ConstructorFailure(int) {
        if (fail) throw std::bad_alloc{};
    }
};

art::Result<int> Input(bool succeed) {
    if (succeed) return art::Result<int>::Success(21);
    return art::Result<int>::Failure(art::Error{
        art::ErrorCode::PermissionDenied, "Denied",
        {{"command_id", "cmd-42"}, {"asset_id", "asset-7"}}});
}
art::Result<int> Transform(bool succeed) {
    auto result = Input(succeed);
    if (!result) return art::Result<int>::Failure(std::move(result).GetError());
    return art::Result<int>::Success(result.Value() * 2);
}
art::Result<void> Execute(bool succeed) {
    auto result = Transform(succeed);
    if (!result) return art::Result<void>::Failure(std::move(result).GetError());
    return art::Result<void>::Success();
}
void Results() {
    auto success = Transform(true);
    CHECK(success.HasValue() && success.Value() == 42);
    const auto constant = art::Result<std::string>::Success("value");
    CHECK(constant.Value() == "value");
    auto failure = Execute(false);
    CHECK(!failure);
    CHECK(failure.GetError().code == art::ErrorCode::PermissionDenied);
    CHECK(failure.GetError().message == "Denied");
    CHECK(failure.GetError().context.size() == 2);
    CHECK(failure.GetError().context[0].key == "command_id");
    CHECK(failure.GetError().context[0].value == "cmd-42");
    CHECK(Execute(true).HasValue());
    auto move_only = art::Result<std::unique_ptr<int>>::Success(
        std::make_unique<int>(99));
    auto owned = std::move(move_only).Value();
    CHECK(*owned == 99);
    auto same_type = art::Result<art::Error>::Success(
        art::Error{art::ErrorCode::NotFound, "payload"});
    CHECK(same_type.HasValue() && same_type.Value().message == "payload");
    static_assert(!std::is_convertible_v<art::Result<int>, bool>);
}
void Handles() {
    art::HandlePool<Item> pool;
    art::HandlePool<Item> other;
    const auto first = pool.Emplace(7).Value();
    CHECK(pool.Size() == 1 && pool.Contains(first));
    CHECK(pool.Get(first).Value()->value == 7);
    CHECK(!other.Get(first));
    CHECK(other.Get(first).GetError().code == art::ErrorCode::NotFound);
    CHECK(!pool.Get({}));
    auto forged = first;
    ++forged.generation;
    CHECK(!pool.Get(forged));
    forged = first;
    forged.index = art::Handle<Item>::invalid_index - 1;
    CHECK(!pool.Contains(forged));
    const auto& constant = pool;
    static_assert(std::is_same_v<decltype(constant.Get(first)),
                                 art::Result<const Item*>>);
    auto* borrowed = pool.Get(first).Value();
    for (int i = 0; i < 1024; ++i) CHECK(pool.Emplace(i).HasValue());
    CHECK(pool.Get(first).Value() == borrowed);
    CHECK(pool.Erase(first).HasValue());
    CHECK(!pool.Contains(first) && !pool.Erase(first));
    auto reused = pool.Emplace(8).Value();
    CHECK(reused.index == first.index);
    CHECK(reused.generation != first.generation);
    CHECK(!pool.Get(first));
    art::HandlePool<Item> moved(std::move(pool));
    CHECK(moved.Contains(reused));
    CHECK(!pool.Contains(reused) && pool.Size() == 0);
    auto new_source = pool.Emplace(10).Value();
    CHECK(new_source.domain != reused.domain);
    auto old_destination = other.Emplace(11).Value();
    other = std::move(moved);
    CHECK(other.Contains(reused) && !other.Contains(old_destination));
    CHECK(!moved.Contains(reused));
    CHECK(pool.Contains(new_source));
    other = std::move(other);
    CHECK(other.Contains(reused));
    static_assert(!std::is_same_v<art::Handle<Item>, art::Handle<int>>);
    static_assert(!std::is_copy_constructible_v<art::HandlePool<Item>>);
}
void Retirement() {
    art::HandlePool<int, std::uint8_t> pool;
    art::Handle<int> first{};
    for (unsigned generation = 1; generation <= 255; ++generation) {
        auto handle = pool.Emplace(42).Value();
        if (generation == 1) first = handle;
        CHECK(handle.index == first.index);
        CHECK(handle.generation == generation);
        CHECK(pool.Erase(handle).HasValue());
        CHECK(!pool.Contains(handle));
    }
    auto after_wrap = pool.Emplace(43).Value();
    CHECK(after_wrap.index != first.index);
    CHECK(after_wrap.generation == 1);
    CHECK(!pool.Contains(first));
}
void AllocationFailure() {
    art::HandlePool<ConstructorFailure> pool;
    ConstructorFailure::fail = true;
    auto initial_failure = pool.Emplace(0);
    CHECK(!initial_failure && pool.Size() == 0);
    ConstructorFailure::fail = false;
    auto handle = pool.Emplace(1).Value();
    CHECK(pool.Erase(handle).HasValue());
    ConstructorFailure::fail = true;
    auto failed = pool.Emplace(2);
    CHECK(!failed && failed.GetError().code == art::ErrorCode::OutOfMemory);
    CHECK(pool.Size() == 0);
    ConstructorFailure::fail = false;
    auto retry = pool.Emplace(3).Value();
    CHECK(retry.index == handle.index && pool.Contains(retry));
}
} // namespace

int main() {
    Results();
    Handles();
    CHECK(Item::live == 0);
    Retirement();
    AllocationFailure();
    return failures == 0 ? 0 : 1;
}
