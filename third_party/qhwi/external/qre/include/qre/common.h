//
//  common.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#ifndef QRE_COMMON_H
#define QRE_COMMON_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#    define QRE_PLATFORM_WINDOWS 1
#    define QRE_PLATFORM_ANDROID 0
#    define QRE_PLATFORM_LINUX   0
#elif defined(__ANDROID__)
#    define QRE_PLATFORM_WINDOWS 0
#    define QRE_PLATFORM_ANDROID 1
#    define QRE_PLATFORM_LINUX   0
#elif defined(__linux__)
#    define QRE_PLATFORM_WINDOWS 0
#    define QRE_PLATFORM_ANDROID 0
#    define QRE_PLATFORM_LINUX   1
#else
#    error "Unknown platform"
#endif

#if defined(_M_X64)
#    include <intrin.h>
#    define QRE_HAS_NEON 0
#    define QRE_HAS_SSE  1
#elif defined(__x86_64__)
#    include <x86intrin.h>
#    define QRE_HAS_NEON 0
#    define QRE_HAS_SSE  1
#elif defined(_M_ARM64)
#    include <intrin.h>
#    define QRE_HAS_NEON 1
#    define QRE_HAS_SSE  0
#elif defined(__aarch64__)
#    include <arm_neon.h>
#    define QRE_HAS_NEON 1
#    define QRE_HAS_SSE  0
#else
#    define QRE_HAS_NEON 0
#    define QRE_HAS_SSE  0
#endif

#if defined(__clang__) || defined(__GNUC__)
#    define QRE_COND_LIKELY(cond)   __builtin_expect(cond, 1)
#    define QRE_COND_UNLIKELY(cond) __builtin_expect(cond, 0)
#    define QRE_DEBUG_BREAK()       __builtin_trap()
#    define QRE_UNREACHABLE()       __builtin_unreachable()
#    define QRE_NO_INLINE           __attribute__((noinline))
#    define QRE_RESTRICT            __restrict__
#elif defined(_MSC_VER)
#    define QRE_COND_LIKELY(cond)   cond
#    define QRE_COND_UNLIKELY(cond) cond
#    ifdef _PREFAST_
#        define QRE_DEBUG_BREAK()
#        define QRE_UNREACHABLE() __analysis_assume(0)
#    else
#        define QRE_DEBUG_BREAK() __debugbreak()
#        define QRE_UNREACHABLE() __assume(0)
#    endif
#    define QRE_NO_INLINE __declspec(noinline)
#    define QRE_RESTRICT  __restrict
#else
#    error "Unknown compiler"
#endif

#define QRE_UNUSED(x)     (void)(x)
#define QRE_CONCAT_(x, y) x##y
#define QRE_CONCAT(x, y)  QRE_CONCAT_(x, y)
#define QRE_STRINGIFY_(x) #x
#define QRE_STRINGIFY(x)  QRE_STRINGIFY_(x)

// Conditional breakpoint. NOT an assert--does not mark the condition as unreachable when asserts are disabled.
#define QRE_DEBUG_BREAK_IF(cond)                                                                                                                                                   \
    do                                                                                                                                                                             \
    {                                                                                                                                                                              \
        if (cond)                                                                                                                                                                  \
        {                                                                                                                                                                          \
            QRE_DEBUG_BREAK();                                                                                                                                                     \
        }                                                                                                                                                                          \
    }                                                                                                                                                                              \
    while (0)

// Default asserts on in non-release builds
#if !defined(QRE_ENABLE_ASSERT) && !defined(NDEBUG) && !defined(__clang_analysis__) && !defined(_PREFAST_)
#    define QRE_ENABLE_ASSERT 1
#endif

#if QRE_ENABLE_ASSERT

#    define QRE_ON_ASSERT(cond, ...)                                                                                                                                               \
        do                                                                                                                                                                         \
        {                                                                                                                                                                          \
            ::qre::DbgOnAssert(cond, __FILE__ "(" QRE_STRINGIFY(__LINE__) ")", __VA_ARGS__);                                                                                       \
            QRE_DEBUG_BREAK();                                                                                                                                                     \
            QRE_UNREACHABLE();                                                                                                                                                     \
        }                                                                                                                                                                          \
        while (0)

#    define QRE_ASSERT_MSG(cond, ...)                                                                                                                                              \
        do                                                                                                                                                                         \
        {                                                                                                                                                                          \
            if (QRE_COND_UNLIKELY(!(cond)))                                                                                                                                        \
            {                                                                                                                                                                      \
                QRE_ON_ASSERT(QRE_STRINGIFY(cond), __VA_ARGS__);                                                                                                                   \
            }                                                                                                                                                                      \
        }                                                                                                                                                                          \
        while (0)

#    define QRE_ASSERT(cond)   QRE_ASSERT_MSG(cond, "Assertion failure")
#    define QRE_ERROR_MSG(...) QRE_ON_ASSERT(nullptr, __VA_ARGS__);
#    define QRE_VERIFY(result) QRE_ASSERT(result)

#else //QRE_ENABLE_ASSERT

#    define QRE_ERROR_MSG(...) QRE_UNREACHABLE()
#    define QRE_ASSERT(cond)                                                                                                                                                       \
        do                                                                                                                                                                         \
        {                                                                                                                                                                          \
            if (!(cond))                                                                                                                                                           \
                QRE_UNREACHABLE();                                                                                                                                                 \
        }                                                                                                                                                                          \
        while (0)
#    define QRE_ASSERT_MSG(cond, ...) QRE_ASSERT(cond)
#    define QRE_VERIFY(result)        QRE_UNUSED(result)

#endif //QRE_ENABLE_ASSERT

// QRE_DEBUG_ASSERT and QRE_DEBUG_ASSERT_MSG compile out altogether if NDEBUG is not defined.
#if !defined(NDEBUG) && QRE_ENABLE_ASSERT
#    define QRE_DEBUG_ASSERT_MSG(cond, ...)                                                                                                                                        \
        do                                                                                                                                                                         \
        {                                                                                                                                                                          \
            if (QRE_COND_UNLIKELY(!(cond)))                                                                                                                                        \
            {                                                                                                                                                                      \
                QRE_ON_ASSERT(QRE_STRINGIFY(cond), __VA_ARGS__);                                                                                                                   \
            }                                                                                                                                                                      \
        }                                                                                                                                                                          \
        while (0)

#    define QRE_DEBUG_ASSERT(cond) QRE_DEBUG_ASSERT_MSG(cond, "Assertion failure")
#else
#    define QRE_DEBUG_ASSERT(cond)
#    define QRE_DEBUG_ASSERT_MSG(cond, ...)
#endif

namespace qre
{

/**
 * @brief Function type used to observe QRE assertion failures.
 *
 * A handler registered with `DbgSetAssertHandler()` is invoked before the
 * default assert behavior. Returning `true` allows normal assert handling to
 * continue; returning `false` suppresses the default handler logic.
 *
 * @note Assertions remain fatal and still break into the debugger when enabled.
 *       A custom handler cannot make assertions non-fatal.
 */
typedef bool (*DbgAssertHandler)(const char* condition, const char* location, const char* message);

/**
 * @brief Registers a callback invoked when a QRE assertion or error macro fires.
 *
 * Pass `nullptr` to remove a previously registered handler and restore the
 * default assert handling behavior.
 *
 * @param handler Handler to invoke before the default assert behavior, or
 *        `nullptr` to unregister the current handler.
 * @note This function has no effect when `QRE_ENABLE_ASSERT` is not enabled.
 */
void DbgSetAssertHandler(DbgAssertHandler handler);

#if QRE_ENABLE_ASSERT

/**
 * @brief Internal helper used by QRE assertion macros.
 *
 * This function is part of the assertion implementation and is not intended to
 * be called directly by user code.
 *
 * @param condition String form of the failed condition, or `nullptr` for
 *        unconditional errors.
 * @param location Source location string describing where the failure occurred.
 * @param fmt Printf-style message format string.
 */
void DbgOnAssert(const char* condition, const char* location, const char* fmt, ...);

#endif //QRE_ENABLE_ASSERT

} //namespace qre

#endif //QRE_COMMON_H
