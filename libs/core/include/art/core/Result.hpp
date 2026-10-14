#pragma once

#include <art/core/Error.hpp>
#include <cassert>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace art {
// Accessing the inactive alternative is a programmer error, asserted in Debug.
template <class T>
class [[nodiscard]] Result {
    static_assert(std::is_object_v<T> && !std::is_array_v<T>);
    static_assert(std::is_nothrow_move_constructible_v<T>,
        "Result values must support non-throwing moves" );
public:
    static Result Success(T value) {
        return Result(std::in_place_index<0>, std::move(value));
    }
    static Result Failure(Error error) {
        return Result(std::in_place_index<1>, std::move(error));
    }
    [[nodiscard]] bool HasValue() const noexcept { return data_.index() == 0; }
    explicit operator bool() const noexcept { return HasValue(); }

    T& Value() & { assert(HasValue()); return std::get<0>(data_); }
    const T& Value() const & { assert(HasValue()); return std::get<0>(data_); }
    T&& Value() && { assert(HasValue()); return std::get<0>(std::move(data_)); }

    Error& GetError() & { assert(!HasValue()); return std::get<1>(data_); }
    const Error& GetError() const & { assert(!HasValue()); return std::get<1>(data_); }
    Error&& GetError() && {
        assert(!HasValue());
        return std::get<1>(std::move(data_));
    }
private:
    template <std::size_t Index, class U>
    explicit Result(std::in_place_index_t<Index> index, U&& value)
        : data_(index, std::forward<U>(value)) {}
    std::variant<T, Error> data_;
};

template <>
class [[nodiscard]] Result<void> {
public:
    static Result Success() { return Result(); }
    static Result Failure(Error error) { return Result(std::move(error)); }
    [[nodiscard]] bool HasValue() const noexcept { return !error_.has_value(); }
    explicit operator bool() const noexcept { return HasValue(); }
    void Value() const { assert(HasValue()); }

    Error& GetError() & { assert(error_); return *error_; }
    const Error& GetError() const & { assert(error_); return *error_; }
    Error&& GetError() && { assert(error_); return std::move(*error_); }
private:
    Result() = default;
    explicit Result(Error error) : error_(std::move(error)) {}
    std::optional<Error> error_;
};
} // namespace art
