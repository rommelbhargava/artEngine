#pragma once
#include <cassert>

namespace art::diagnostics::detail {
inline bool Verify(bool condition) noexcept {
    assert(condition);
    return condition;
}
}
// ASSERT is only for programmer invariants; it may not evaluate in Release.
#define ART_ASSERT(expression) assert(expression)
// VERIFY always evaluates once and returns bool, including in Release.
#define ART_VERIFY(expression) (::art::diagnostics::detail::Verify(static_cast<bool>(expression)))
