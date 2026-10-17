//
//  unicode.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_UNICODE_H
#define QRE_UNICODE_H

#include <qre/common.h>

namespace qre
{

/**
 * @brief Encodes a Unicode code point as UTF-8.
 *
 * @param dst       Destination buffer. May be null to count the required code units without writing.
 * @param codePoint The Unicode code point to encode.
 * @return Number of code units written (or that would be written if `dst` is null).
 *
 * @pre `codePoint` must be a valid Unicode scalar value.
 */
size_t Utf8Encode(char8_t* dst, char32_t codePoint);

/**
 * @brief Decodes one UTF-8 code point from `src`.
 *
 * Invalid encodings are replaced with the Unicode replacement character (U+FFFD).
 *
 * @param codePoint Receives the decoded code point. May be null.
 * @param src       Pointer to the first code unit of the sequence.
 * @return Number of code units consumed.
 */
size_t Utf8Decode(char32_t* codePoint, const char8_t* src);

/** @brief Encodes a Unicode code point as UTF-16. @see Utf8Encode */
size_t Utf16Encode(char16_t* dst, char32_t codePoint);
/** @brief Decodes one UTF-16 code point from `src`. Invalid encodings become U+FFFD. @see Utf8Decode */
size_t Utf16Decode(char32_t* codePoint, const char16_t* src);

/** @brief Encodes a Unicode code point as UTF-32. @see Utf8Encode */
size_t Utf32Encode(char32_t* dst, char32_t codePoint);
/** @brief Decodes one UTF-32 code point from `src`. Invalid encodings become U+FFFD. @see Utf8Decode */
size_t Utf32Decode(char32_t* codePoint, const char32_t* src);

/** @brief Encodes a Unicode code point as a `char` sequence (treated as UTF-8). @see Utf8Encode */
size_t CharEncode(char* dst, char32_t codePoint);
/** @brief Decodes one code point from a `char` sequence (treated as UTF-8). @see Utf8Decode */
size_t CharDecode(char32_t* codePoint, const char* src);

/**
 * @brief Encodes a Unicode code point as a `wchar_t` sequence.
 *
 * `wchar_t` is treated as UTF-16 on Windows and UTF-32 on Linux.
 * @see Utf8Encode
 */
size_t WideCharEncode(wchar_t* dst, char32_t codePoint);
/** @brief Decodes one code point from a `wchar_t` sequence. @see Utf8Decode */
size_t WideCharDecode(char32_t* codePoint, const wchar_t* src);

/**
 * @brief Converts a null-terminated UTF-8 string to another encoding, replacing invalid sequences with U+FFFD.
 *
 * Unless `dstSize` is 0, the destination is always null-terminated. Pass `dst = nullptr` and
 * `dstSize = 0` to calculate the required buffer size without writing.
 *
 * @param dst     Destination buffer. May be null if `dstSize` is 0.
 * @param dstSize Size of the destination buffer in code units. Pass 0 to count only.
 * @param src     Null-terminated source string.
 * @return Number of code units needed to encode the result, not including the null terminator.
 *         If this value is >= `dstSize`, truncation occurred.
 *
 * @note `Utf8ToUtf8` can be used to validate and re-encode a UTF-8 string, replacing invalid sequences.
 */
size_t Utf8ToUtf8(char8_t* dst, size_t dstSize, const char8_t* src);
/** @brief Converts a null-terminated UTF-8 string to UTF-16. @see Utf8ToUtf8 */
size_t Utf8ToUtf16(char16_t* dst, size_t dstSize, const char8_t* src);
/** @brief Converts a null-terminated UTF-8 string to UTF-32. @see Utf8ToUtf8 */
size_t Utf8ToUtf32(char32_t* dst, size_t dstSize, const char8_t* src);
/** @brief Converts a null-terminated UTF-8 string to a `char` string (treated as UTF-8). @see Utf8ToUtf8 */
size_t Utf8ToChar(char* dst, size_t dstSize, const char8_t* src);
/** @brief Converts a null-terminated UTF-8 string to a `wchar_t` string. @see Utf8ToUtf8 */
size_t Utf8ToWideChar(wchar_t* dst, size_t dstSize, const char8_t* src);

/** @brief Converts a null-terminated UTF-16 string to UTF-8. @see Utf8ToUtf8 */
size_t Utf16ToUtf8(char8_t* dst, size_t dstSize, const char16_t* src);
/** @brief Converts a null-terminated UTF-16 string to UTF-16. @see Utf8ToUtf8 */
size_t Utf16ToUtf16(char16_t* dst, size_t dstSize, const char16_t* src);
/** @brief Converts a null-terminated UTF-16 string to UTF-32. @see Utf8ToUtf8 */
size_t Utf16ToUtf32(char32_t* dst, size_t dstSize, const char16_t* src);
/** @brief Converts a null-terminated UTF-16 string to a `char` string. @see Utf8ToUtf8 */
size_t Utf16ToChar(char* dst, size_t dstSize, const char16_t* src);
/** @brief Converts a null-terminated UTF-16 string to a `wchar_t` string. @see Utf8ToUtf8 */
size_t Utf16ToWideChar(wchar_t* dst, size_t dstSize, const char16_t* src);

/** @brief Converts a null-terminated UTF-32 string to UTF-8. @see Utf8ToUtf8 */
size_t Utf32ToUtf8(char8_t* dst, size_t dstSize, const char32_t* src);
/** @brief Converts a null-terminated UTF-32 string to UTF-16. @see Utf8ToUtf8 */
size_t Utf32ToUtf16(char16_t* dst, size_t dstSize, const char32_t* src);
/** @brief Converts a null-terminated UTF-32 string to UTF-32. @see Utf8ToUtf8 */
size_t Utf32ToUtf32(char32_t* dst, size_t dstSize, const char32_t* src);
/** @brief Converts a null-terminated UTF-32 string to a `char` string. @see Utf8ToUtf8 */
size_t Utf32ToChar(char* dst, size_t dstSize, const char32_t* src);
/** @brief Converts a null-terminated UTF-32 string to a `wchar_t` string. @see Utf8ToUtf8 */
size_t Utf32ToWideChar(wchar_t* dst, size_t dstSize, const char32_t* src);

/** @brief Converts a null-terminated `char` string (treated as UTF-8) to UTF-8. @see Utf8ToUtf8 */
size_t CharToUtf8(char8_t* dst, size_t dstSize, const char* src);
/** @brief Converts a null-terminated `char` string to UTF-16. @see Utf8ToUtf8 */
size_t CharToUtf16(char16_t* dst, size_t dstSize, const char* src);
/** @brief Converts a null-terminated `char` string to UTF-32. @see Utf8ToUtf8 */
size_t CharToUtf32(char32_t* dst, size_t dstSize, const char* src);
/** @brief Copies a null-terminated `char` string, replacing invalid UTF-8 sequences. @see Utf8ToUtf8 */
size_t CharToChar(char* dst, size_t dstSize, const char* src);
/** @brief Converts a null-terminated `char` string to a `wchar_t` string. @see Utf8ToUtf8 */
size_t CharToWideChar(wchar_t* dst, size_t dstSize, const char* src);

/** @brief Converts a null-terminated `wchar_t` string to UTF-8. @see Utf8ToUtf8 */
size_t WideCharToUtf8(char8_t* dst, size_t dstSize, const wchar_t* src);
/** @brief Converts a null-terminated `wchar_t` string to UTF-16. @see Utf8ToUtf8 */
size_t WideCharToUtf16(char16_t* dst, size_t dstSize, const wchar_t* src);
/** @brief Converts a null-terminated `wchar_t` string to UTF-32. @see Utf8ToUtf8 */
size_t WideCharToUtf32(char32_t* dst, size_t dstSize, const wchar_t* src);
/** @brief Converts a null-terminated `wchar_t` string to a `char` string. @see Utf8ToUtf8 */
size_t WideCharToChar(char* dst, size_t dstSize, const wchar_t* src);
/** @brief Copies a null-terminated `wchar_t` string, replacing invalid sequences. @see Utf8ToUtf8 */
size_t WideCharToWideChar(wchar_t* dst, size_t dstSize, const wchar_t* src);

/**
 * @brief Converts a null-terminated UTF-8 string to UTF-8 into a fixed-size array.
 * @see Utf8ToUtf8(char8_t*, size_t, const char8_t*)
 */
template <size_t N>
static inline size_t Utf8ToUtf8(char8_t (&dst)[N], const char8_t* src)
{
    return Utf8ToUtf8(dst, N, src);
}

/** @brief Array-destination overload. @see Utf8ToUtf16(char16_t*, size_t, const char8_t*) */
template <size_t N>
static inline size_t Utf8ToUtf16(char16_t (&dst)[N], const char8_t* src)
{
    return Utf8ToUtf16(dst, N, src);
}

/** @brief Array-destination overload. @see Utf8ToUtf32(char32_t*, size_t, const char8_t*) */
template <size_t N>
static inline size_t Utf8ToUtf32(char32_t (&dst)[N], const char8_t* src)
{
    return Utf8ToUtf32(dst, N, src);
}

/** @brief Array-destination overload. @see Utf8ToChar(char*, size_t, const char8_t*) */
template <size_t N>
static inline size_t Utf8ToChar(char (&dst)[N], const char8_t* src)
{
    return Utf8ToChar(dst, N, src);
}

/** @brief Array-destination overload. @see Utf8ToWideChar(wchar_t*, size_t, const char8_t*) */
template <size_t N>
static inline size_t Utf8ToWideChar(wchar_t (&dst)[N], const char8_t* src)
{
    return Utf8ToWideChar(dst, N, src);
}

/** @brief Array-destination overload. @see Utf16ToUtf8(char8_t*, size_t, const char16_t*) */
template <size_t N>
static inline size_t Utf16ToUtf8(char8_t (&dst)[N], const char16_t* src)
{
    return Utf16ToUtf8(dst, N, src);
}

/** @brief Array-destination overload. @see Utf16ToUtf16(char16_t*, size_t, const char16_t*) */
template <size_t N>
static inline size_t Utf16ToUtf16(char16_t (&dst)[N], const char16_t* src)
{
    return Utf16ToUtf16(dst, N, src);
}

/** @brief Array-destination overload. @see Utf16ToUtf32(char32_t*, size_t, const char16_t*) */
template <size_t N>
static inline size_t Utf16ToUtf32(char32_t (&dst)[N], const char16_t* src)
{
    return Utf16ToUtf32(dst, N, src);
}

/** @brief Array-destination overload. @see Utf16ToChar(char*, size_t, const char16_t*) */
template <size_t N>
static inline size_t Utf16ToChar(char (&dst)[N], const char16_t* src)
{
    return Utf16ToChar(dst, N, src);
}

/** @brief Array-destination overload. @see Utf16ToWideChar(wchar_t*, size_t, const char16_t*) */
template <size_t N>
static inline size_t Utf16ToWideChar(wchar_t (&dst)[N], const char16_t* src)
{
    return Utf16ToWideChar(dst, N, src);
}

/** @brief Array-destination overload. @see Utf32ToUtf8(char8_t*, size_t, const char32_t*) */
template <size_t N>
static inline size_t Utf32ToUtf8(char8_t (&dst)[N], const char32_t* src)
{
    return Utf32ToUtf8(dst, N, src);
}

/** @brief Array-destination overload. @see Utf32ToUtf16(char16_t*, size_t, const char32_t*) */
template <size_t N>
static inline size_t Utf32ToUtf16(char16_t (&dst)[N], const char32_t* src)
{
    return Utf32ToUtf16(dst, N, src);
}

/** @brief Array-destination overload. @see Utf32ToUtf32(char32_t*, size_t, const char32_t*) */
template <size_t N>
static inline size_t Utf32ToUtf32(char32_t (&dst)[N], const char32_t* src)
{
    return Utf32ToUtf32(dst, N, src);
}

/** @brief Array-destination overload. @see Utf32ToChar(char*, size_t, const char32_t*) */
template <size_t N>
static inline size_t Utf32ToChar(char (&dst)[N], const char32_t* src)
{
    return Utf32ToChar(dst, N, src);
}

/** @brief Array-destination overload. @see Utf32ToWideChar(wchar_t*, size_t, const char32_t*) */
template <size_t N>
static inline size_t Utf32ToWideChar(wchar_t (&dst)[N], const char32_t* src)
{
    return Utf32ToWideChar(dst, N, src);
}

/** @brief Array-destination overload. @see CharToUtf8(char8_t*, size_t, const char*) */
template <size_t N>
static inline size_t CharToUtf8(char8_t (&dst)[N], const char* src)
{
    return CharToUtf8(dst, N, src);
}

/** @brief Array-destination overload. @see CharToUtf16(char16_t*, size_t, const char*) */
template <size_t N>
static inline size_t CharToUtf16(char16_t (&dst)[N], const char* src)
{
    return CharToUtf16(dst, N, src);
}

/** @brief Array-destination overload. @see CharToUtf32(char32_t*, size_t, const char*) */
template <size_t N>
static inline size_t CharToUtf32(char32_t (&dst)[N], const char* src)
{
    return CharToUtf32(dst, N, src);
}

/** @brief Array-destination overload. @see CharToChar(char*, size_t, const char*) */
template <size_t N>
static inline size_t CharToChar(char (&dst)[N], const char* src)
{
    return CharToChar(dst, N, src);
}

/** @brief Array-destination overload. @see CharToWideChar(wchar_t*, size_t, const char*) */
template <size_t N>
static inline size_t CharToWideChar(wchar_t (&dst)[N], const char* src)
{
    return CharToWideChar(dst, N, src);
}

/** @brief Array-destination overload. @see WideCharToUtf8(char8_t*, size_t, const wchar_t*) */
template <size_t N>
static inline size_t WideCharToUtf8(char8_t (&dst)[N], const wchar_t* src)
{
    return WideCharToUtf8(dst, N, src);
}

/** @brief Array-destination overload. @see WideCharToUtf16(char16_t*, size_t, const wchar_t*) */
template <size_t N>
static inline size_t WideCharToUtf16(char16_t (&dst)[N], const wchar_t* src)
{
    return WideCharToUtf16(dst, N, src);
}

/** @brief Array-destination overload. @see WideCharToUtf32(char32_t*, size_t, const wchar_t*) */
template <size_t N>
static inline size_t WideCharToUtf32(char32_t (&dst)[N], const wchar_t* src)
{
    return WideCharToUtf32(dst, N, src);
}

/** @brief Array-destination overload. @see WideCharToChar(char*, size_t, const wchar_t*) */
template <size_t N>
static inline size_t WideCharToChar(char (&dst)[N], const wchar_t* src)
{
    return WideCharToChar(dst, N, src);
}

/** @brief Array-destination overload. @see WideCharToWideChar(wchar_t*, size_t, const wchar_t*) */
template <size_t N>
static inline size_t WideCharToWideChar(wchar_t (&dst)[N], const wchar_t* src)
{
    return WideCharToWideChar(dst, N, src);
}

} // namespace qre

#endif //QRE_UNICODE_H
