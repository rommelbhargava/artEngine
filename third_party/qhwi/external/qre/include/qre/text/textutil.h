//
//  textutil.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_TEXTUTIL_H
#define QRE_TEXTUTIL_H

#include <qre/common.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#if QRE_PLATFORM_LINUX
#    include <bsd/string.h>
#endif

namespace qre
{

/**
 * @brief Formats a string into a fixed-size buffer using a va_list, always null-terminating.
 *
 * @param dst   Destination buffer.
 * @param dstSz Size of the destination buffer in bytes.
 * @param fmt   printf-style format string.
 * @param args  Argument list.
 * @return `true` if the output fit within the buffer; `false` if it was truncated.
 */
inline bool VPrintfSafe(char* dst, size_t dstSz, const char* fmt, va_list args)
{
#ifdef _MSC_VER
    return vsnprintf_s(dst, dstSz, _TRUNCATE, fmt, args) >= 0;
#else
    return vsnprintf(dst, dstSz, fmt, args) < int(dstSz);
#endif
}

/**
 * @brief Formats a string into a fixed-size array using a va_list, always null-terminating.
 * @see VPrintfSafe(char*, size_t, const char*, va_list)
 */
template <size_t N>
inline bool VPrintfSafe(char (&dst)[N], const char* fmt, va_list args)
{
    return VPrintfSafe(dst, N, fmt, args);
}

/**
 * @brief Formats a string into a fixed-size buffer, always null-terminating.
 *
 * @param dst   Destination buffer.
 * @param dstSz Size of the destination buffer in bytes.
 * @param fmt   printf-style format string.
 * @return `true` if the output fit within the buffer; `false` if it was truncated.
 */
inline bool PrintfSafe(char* dst, size_t dstSz, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    bool ret = VPrintfSafe(dst, dstSz, fmt, args);
    va_end(args);
    return ret;
}

/**
 * @brief Formats a string into a fixed-size array, always null-terminating.
 * @see PrintfSafe(char*, size_t, const char*, ...)
 */
template <size_t N>
inline bool PrintfSafe(char (&dst)[N], const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    bool ret = VPrintfSafe(dst, N, fmt, args);
    va_end(args);
    return ret;
}

/**
 * @brief Copies a string into a fixed-size buffer, always null-terminating.
 *
 * @param dst   Destination buffer.
 * @param dstSz Size of the destination buffer in bytes.
 * @param src   Null-terminated source string.
 * @return `true` if the entire source string fit; `false` if it was truncated.
 */
inline bool StrCpySafe(char* dst, size_t dstSz, const char* src)
{
#ifdef _MSC_VER
    return strncpy_s(dst, dstSz, src, _TRUNCATE) == 0;
#else
    return strlcpy(dst, src, dstSz) < dstSz;
#endif
}

/**
 * @brief Copies a string into a fixed-size array, always null-terminating.
 * @see StrCpySafe(char*, size_t, const char*)
 */
template <size_t N>
inline bool StrCpySafe(char (&dst)[N], const char* src)
{
    return StrCpySafe(dst, N, src);
}

/**
 * @brief Appends a string to a fixed-size buffer, always null-terminating.
 *
 * @param dst   Destination buffer containing an existing null-terminated string.
 * @param dstSz Total size of the destination buffer in bytes.
 * @param src   Null-terminated string to append.
 * @return `true` if the entire source string fit; `false` if it was truncated.
 */
inline bool StrCatSafe(char* dst, size_t dstSz, const char* src)
{
#ifdef _MSC_VER
    return strncat_s(dst, dstSz, src, _TRUNCATE) == 0;
#else
    return strlcat(dst, src, dstSz) < dstSz;
#endif
}

/**
 * @brief Appends a string to a fixed-size array, always null-terminating.
 * @see StrCatSafe(char*, size_t, const char*)
 */
template <size_t N>
inline bool StrCatSafe(char (&dst)[N], const char* src)
{
    return StrCatSafe(dst, N, src);
}

} // namespace qre

#endif //QRE_TEXTUTIL_H
