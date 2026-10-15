#include <catch2/catch_test_macros.hpp>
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
    REQUIRE((success.HasValue() && success.Value() == 42));
    const auto constant = art::Result<std::string>::Success("value");
    REQUIRE((constant.Value() == "value"));
    auto failure = Execute(false);
    REQUIRE((!failure));
    REQUIRE((failure.GetError().code == art::ErrorCode::PermissionDenied));
    REQUIRE((failure.GetError().message == "Denied"));
    REQUIRE((failure.GetError().context.size() == 2));
    REQUIRE((failure.GetError().context[0].key == "command_id"));
    REQUIRE((failure.GetError().context[0].value == "cmd-42"));
    REQUIRE((Execute(true).HasValue()));
    auto move_only = art::Result<std::unique_ptr<int>>::Success(
        std::make_unique<int>(99));
    auto owned = std::move(move_only).Value();
    REQUIRE((*owned == 99));
    auto same_type = art::Result<art::Error>::Success(
        art::Error{art::ErrorCode::NotFound, "payload"});
    REQUIRE((same_type.HasValue() && same_type.Value().message == "payload"));
    static_assert(!std::is_convertible_v<art::Result<int>, bool>);
}
void Handles() {
    art::HandlePool<Item> pool;
    art::HandlePool<Item> other;
    const auto first = pool.Emplace(7).Value();
    REQUIRE((pool.Size() == 1 && pool.Contains(first)));
    REQUIRE((pool.Get(first).Value()->value == 7));
    REQUIRE((!other.Get(first)));
    REQUIRE((other.Get(first).GetError().code == art::ErrorCode::NotFound));
    REQUIRE((!pool.Get({})));
    auto forged = first;
    ++forged.generation;
    REQUIRE((!pool.Get(forged)));
    forged = first;
    forged.index = art::Handle<Item>::invalid_index - 1;
    REQUIRE((!pool.Contains(forged)));
    const auto& constant = pool;
    static_assert(std::is_same_v<decltype(constant.Get(first)),
                                 art::Result<const Item*>>);
    auto* borrowed = pool.Get(first).Value();
    for (int i = 0; i < 1024; ++i) REQUIRE((pool.Emplace(i).HasValue()));
    REQUIRE((pool.Get(first).Value() == borrowed));
    REQUIRE((pool.Erase(first).HasValue()));
    REQUIRE((!pool.Contains(first) && !pool.Erase(first)));
    auto reused = pool.Emplace(8).Value();
    REQUIRE((reused.index == first.index));
    REQUIRE((reused.generation != first.generation));
    REQUIRE((!pool.Get(first)));
    art::HandlePool<Item> moved(std::move(pool));
    REQUIRE((moved.Contains(reused)));
    REQUIRE((!pool.Contains(reused) && pool.Size() == 0));
    auto new_source = pool.Emplace(10).Value();
    REQUIRE((new_source.domain != reused.domain));
    auto old_destination = other.Emplace(11).Value();
    other = std::move(moved);
    REQUIRE((other.Contains(reused) && !other.Contains(old_destination)));
    REQUIRE((!moved.Contains(reused)));
    REQUIRE((pool.Contains(new_source)));
    other = std::move(other);
    REQUIRE((other.Contains(reused)));
    static_assert(!std::is_same_v<art::Handle<Item>, art::Handle<int>>);
    static_assert(!std::is_copy_constructible_v<art::HandlePool<Item>>);
}
void Retirement() {
    art::HandlePool<int, std::uint8_t> pool;
    art::Handle<int> first{};
    for (unsigned generation = 1; generation <= 255; ++generation) {
        auto handle = pool.Emplace(42).Value();
        if (generation == 1) first = handle;
        REQUIRE((handle.index == first.index));
        REQUIRE((handle.generation == generation));
        REQUIRE((pool.Erase(handle).HasValue()));
        REQUIRE((!pool.Contains(handle)));
    }
    auto after_wrap = pool.Emplace(43).Value();
    REQUIRE((after_wrap.index != first.index));
    REQUIRE((after_wrap.generation == 1));
    REQUIRE((!pool.Contains(first)));
}
void AllocationFailure() {
    art::HandlePool<ConstructorFailure> pool;
    ConstructorFailure::fail = true;
    auto initial_failure = pool.Emplace(0);
    REQUIRE((!initial_failure && pool.Size() == 0));
    ConstructorFailure::fail = false;
    auto handle = pool.Emplace(1).Value();
    REQUIRE((pool.Erase(handle).HasValue()));
    ConstructorFailure::fail = true;
    auto failed = pool.Emplace(2);
    REQUIRE((!failed && failed.GetError().code == art::ErrorCode::OutOfMemory));
    REQUIRE((pool.Size() == 0));
    ConstructorFailure::fail = false;
    auto retry = pool.Emplace(3).Value();
    REQUIRE((retry.index == handle.index && pool.Contains(retry)));
}
} // namespace

TEST_CASE("Result value and error propagation", "[headless][core]") { Results(); }
TEST_CASE("Pool identity lifetime and moves", "[headless][core]") { Handles(); REQUIRE(Item::live == 0); }
TEST_CASE("Generation exhaustion retires slots", "[headless][core]") { Retirement(); }
TEST_CASE("Pool allocation failure preserves state", "[headless][core]") { AllocationFailure(); }
