//
//  unicode.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <qre/text/unicode.h>

namespace qre
{

static constexpr char32_t LastCodePoint = 0x10ffff;
static constexpr char32_t ReplacementCharacter = 0xfffd;

static constexpr bool isHighSurrogate(const char32_t codePoint)
{
    return 0xd800 <= codePoint && codePoint < 0xdc00;
}

static constexpr bool isLowSurrogate(const char32_t codePoint)
{
    return 0xdc00 <= codePoint && codePoint < 0xe000;
}

static constexpr bool isSurrogate(const char32_t codePoint)
{
    return 0xd800 <= codePoint && codePoint < 0xe000;
}

static constexpr bool isNonCharacter(const char32_t codePoint)
{
    if (0xfdd0 <= codePoint && codePoint < 0xfdf0)
    {
        return true;
    }

    // the last two code points in each plane are reserved
    if ((codePoint & 0xfffe) == 0xfffe)
    {
        return true;
    }

    return false;
}

static constexpr bool isValidCodePoint(const char32_t codePoint)
{
    return codePoint <= LastCodePoint && !isSurrogate(codePoint) && !isNonCharacter(codePoint);
}

/**
 * @brief Converts a null-terminated string from one Unicode encoding to another.
 *
 * Decodes each code point from `src` using `decode`, then re-encodes it using `encode`.
 * Invalid code points are replaced with U+FFFD by the individual decode functions.
 * Unless `dstSize` is 0, the destination is always null-terminated.
 *
 * @tparam Src     Source code unit type.
 * @tparam Dst     Destination code unit type.
 * @tparam Encoder Callable with signature `size_t(Dst*, char32_t)`.
 * @tparam Decoder Callable with signature `size_t(char32_t*, const Src*)`.
 * @param dst     Destination buffer. May be null if `dstSize` is 0.
 * @param dstSize Size of the destination buffer in code units.
 * @param encode  Encoder function for the destination encoding.
 * @param src     Null-terminated source string.
 * @param decode  Decoder function for the source encoding.
 * @return Number of code units needed to encode the result, not including the null terminator.
 *
 * @pre `dst != nullptr || dstSize == 0`
 * @pre `src != nullptr`
 */
// Implementation note: transformString performs a two-pass approach per code point — first
// calling encode(nullptr, ucs) to count the required units, then encode(dst, ucs) to write
// them only if space remains. This avoids a separate sizing pass over the whole string.
template <typename Src, typename Dst, typename Encoder, typename Decoder>
static size_t transformString(Dst* dst, const size_t dstSize, Encoder encode, const Src* src, Decoder decode)
{
    QRE_ASSERT_MSG(dst != nullptr || dstSize == 0, "If dst is nullptr, dstSize must be 0.");
    QRE_ASSERT_MSG(dst == nullptr || dstSize >= sizeof(Dst), "If dst is non-null, dstSize must be large enough to encode the null terminator.");
    QRE_ASSERT(decode != nullptr);
    QRE_ASSERT(src != nullptr);
    QRE_ASSERT(encode != nullptr);

    size_t encodedSize = 0;
    while (*src)
    {
        char32_t ucs;
        src += decode(&ucs, src);

        encodedSize += encode(nullptr, ucs);

        if (encodedSize < dstSize)
        {
            dst += encode(dst, ucs);
        }
    }

    if (dst)
    {
        *dst = Dst(0);
    }
    return encodedSize;
}

// Implementation note: Utf8Encode uses the standard UTF-8 variable-length encoding:
// 1 byte for U+0000–U+007F, 2 for U+0080–U+07FF, 3 for U+0800–U+FFFF, 4 for U+10000–U+10FFFF.
size_t Utf8Encode(char8_t* dst, char32_t codePoint)
{
    QRE_ASSERT(isValidCodePoint(codePoint));

    if (codePoint <= 0x7f)
    {
        if (dst)
        {
            dst[0] = char8_t(codePoint);
        }

        return 1;
    }
    else if (codePoint <= 0x7ff)
    {
        if (dst)
        {
            dst[0] = char8_t(0xc0 | ((codePoint >> 6) & 0x1f));
            dst[1] = char8_t(0x80 | ((codePoint >> 0) & 0x3f));
        }

        return 2;
    }
    else if (codePoint <= 0xffff)
    {
        if (dst)
        {
            dst[0] = char8_t(0xe0 | ((codePoint >> 12) & 0x0f));
            dst[1] = char8_t(0x80 | ((codePoint >> 6) & 0x3f));
            dst[2] = char8_t(0x80 | ((codePoint >> 0) & 0x3f));
        }

        return 3;
    }
    else
    {
        if (dst)
        {
            dst[0] = char8_t(0xf0 | ((codePoint >> 18) & 0x07));
            dst[1] = char8_t(0x80 | ((codePoint >> 12) & 0x3f));
            dst[2] = char8_t(0x80 | ((codePoint >> 6) & 0x3f));
            dst[3] = char8_t(0x80 | ((codePoint >> 0) & 0x3f));
        }

        return 4;
    }
}

// Implementation note: Utf8Decode validates the continuation bytes of each multi-byte sequence
// and checks for overlong encodings by re-encoding the decoded value and comparing lengths.
// 5- and 6-byte sequences are consumed but always produce U+FFFD since they cannot be valid.
size_t Utf8Decode(char32_t* codePoint, const char8_t* src)
{
    QRE_ASSERT(src != nullptr);
    char32_t dec = ReplacementCharacter;
    size_t len = 1;

    if ((src[0] & 0x80) == 0)
    {
        dec = static_cast<char32_t>(src[0]);
    }
    else if ((src[0] & 0xe0) == 0xc0)
    {
        if ((src[1] & 0xc0) == 0x80)
        {
            ++len;
            dec = (src[0] & 0x1f) << 6;
            dec |= (src[1] & 0x3f) << 0;
        }
    }
    else if ((src[0] & 0xf0) == 0xe0)
    {
        if ((src[1] & 0xc0) == 0x80)
        {
            ++len;
            if ((src[2] & 0xc0) == 0x80)
            {
                ++len;
                dec = (src[0] & 0x0f) << 12;
                dec |= (src[1] & 0x3f) << 6;
                dec |= (src[2] & 0x3f) << 0;
            }
        }
    }
    else if ((src[0] & 0xf8) == 0xf0)
    {
        if ((src[1] & 0xc0) == 0x80)
        {
            ++len;
            if ((src[2] & 0xc0) == 0x80)
            {
                ++len;
                if ((src[3] & 0xc0) == 0x80)
                {
                    ++len;
                    dec = (src[0] & 0x07) << 18;
                    dec |= (src[1] & 0x3f) << 12;
                    dec |= (src[2] & 0x3f) << 6;
                    dec |= (src[3] & 0x3f) << 0;
                }
            }
        }
    }
    else if ((src[0] & 0xfc) == 0xf8)
    {
        // 5-byte sequence. Will never be a valid code point, but we consume as many continuation characters as possible
        for (int i = 1; i < 5; ++i)
        {
            if ((src[i] & 0xc0) == 0x80)
            {
                ++len;
            }
            else
            {
                break;
            }
        }
    }
    else if ((src[0] & 0xfe) == 0xfc)
    {
        // 6-byte sequence. Will never be a valid code point, but we consume as many continuation characters as possible
        for (int i = 1; i < 6; ++i)
        {
            if ((src[i] & 0xc0) == 0x80)
            {
                ++len;
            }
            else
            {
                break;
            }
        }
    }

    // check for overlong encodings and invalid code points
    if (!isValidCodePoint(dec) || len != Utf8Encode(nullptr, dec))
    {
        dec = ReplacementCharacter;
    }

    if (codePoint)
    {
        *codePoint = dec;
    }

    return len;
}

// Encode a Unicode code point as UTF-16.
// Code points in the Basic Multilingual Plane (U+0000–U+FFFF) are stored as a single code unit.
// Supplementary code points (U+10000–U+10FFFF) are encoded as a surrogate pair using the
// standard formula: subtract 0x10000, split into 10-bit halves, add 0xD800/0xDC00.
size_t Utf16Encode(char16_t* dst, char32_t codePoint)
{
    QRE_ASSERT(isValidCodePoint(codePoint));

    if (codePoint > 0xffff)
    {
        const char32_t c = codePoint - 0x10000;
        if (dst)
        {
            dst[0] = 0xd800 + char16_t(c >> 10);
            dst[1] = 0xdc00 + char16_t(c & 0x3ff);
        }
        return 2;
    }
    else
    {
        if (dst)
        {
            dst[0] = char16_t(codePoint);
        }
        return 1;
    }
}

// Decode one UTF-16 code point from src.
// A high surrogate followed by a low surrogate is decoded as a supplementary code point.
// An isolated surrogate (high without a following low, or a bare low surrogate) produces U+FFFD.
// Non-character code points are also replaced with U+FFFD.
size_t Utf16Decode(char32_t* codePoint, const char16_t* src)
{
    QRE_ASSERT(src != nullptr);

    char32_t dec = ReplacementCharacter;
    size_t len = 1;

    if (isHighSurrogate(static_cast<char32_t>(src[0])))
    {
        if (isLowSurrogate(static_cast<char32_t>(src[1])))
        {
            ++len;
            dec = 0x10000 + (((src[0] - 0xd800) << 10) | (src[1] - 0xdc00));
        }
        // else: isolated high surrogate → leave dec as ReplacementCharacter.
    }
    else
    {
        if (!isLowSurrogate(static_cast<char32_t>(src[0])))
        {
            dec = static_cast<char32_t>(src[0]);
        }
        // else: isolated low surrogate → leave dec as ReplacementCharacter.
    }

    if (codePoint)
    {
        if (isNonCharacter(dec))
        {
            *codePoint = ReplacementCharacter;
        }
        else
        {
            *codePoint = dec;
        }
    }

    return len;
}

size_t Utf32Encode(char32_t* dst, char32_t codePoint)
{
    QRE_ASSERT(isValidCodePoint(codePoint));

    if (dst)
    {
        *dst = codePoint;
    }
    return 1;
}

size_t Utf32Decode(char32_t* codePoint, const char32_t* src)
{
    QRE_ASSERT(src != nullptr);

    if (codePoint)
    {
        if (isValidCodePoint(src[0]))
        {
            *codePoint = src[0];
        }
        else
        {
            *codePoint = ReplacementCharacter;
        }
    }
    return 1;
}

size_t CharEncode(char* dst, char32_t codePoint)
{
    return Utf8Encode(reinterpret_cast<char8_t*>(dst), codePoint);
}

size_t CharDecode(char32_t* codePoint, const char* src)
{
    return Utf8Decode(codePoint, reinterpret_cast<const char8_t*>(src));
}

// Encode/decode using the platform-native wchar_t encoding.
// On Windows, wchar_t is 16-bit (UTF-16); on Linux it is 32-bit (UTF-32).
// The correct overload is selected at compile time via if constexpr.
size_t WideCharEncode(wchar_t* dst, char32_t codePoint)
{
    if constexpr (sizeof(wchar_t) == sizeof(char32_t))
    {
        return Utf32Encode(reinterpret_cast<char32_t*>(dst), codePoint);
    }
    else
    {
        return Utf16Encode(reinterpret_cast<char16_t*>(dst), codePoint);
    }
}

size_t WideCharDecode(char32_t* codePoint, const wchar_t* src)
{
    if constexpr (sizeof(wchar_t) == sizeof(char32_t))
    {
        return Utf32Decode(codePoint, reinterpret_cast<const char32_t*>(src));
    }
    else
    {
        return Utf16Decode(codePoint, reinterpret_cast<const char16_t*>(src));
    }
}

size_t Utf8ToUtf8(char8_t* dst, size_t dstSize, const char8_t* src)
{
    return transformString(dst, dstSize, Utf8Encode, src, Utf8Decode);
}

size_t Utf8ToUtf16(char16_t* dst, size_t dstSize, const char8_t* src)
{
    return transformString(dst, dstSize, Utf16Encode, src, Utf8Decode);
}

size_t Utf8ToUtf32(char32_t* dst, size_t dstSize, const char8_t* src)
{
    return transformString(dst, dstSize, Utf32Encode, src, Utf8Decode);
}

size_t Utf8ToChar(char* dst, size_t dstSize, const char8_t* src)
{
    return transformString(dst, dstSize, CharEncode, src, Utf8Decode);
}

size_t Utf8ToWideChar(wchar_t* dst, size_t dstSize, const char8_t* src)
{
    return transformString(dst, dstSize, WideCharEncode, src, Utf8Decode);
}

size_t Utf16ToUtf16(char16_t* dst, size_t dstSize, const char16_t* src)
{
    return transformString(dst, dstSize, Utf16Encode, src, Utf16Decode);
}

size_t Utf16ToUtf8(char8_t* dst, size_t dstSize, const char16_t* src)
{
    return transformString(dst, dstSize, Utf8Encode, src, Utf16Decode);
}

size_t Utf16ToUtf32(char32_t* dst, size_t dstSize, const char16_t* src)
{
    return transformString(dst, dstSize, Utf32Encode, src, Utf16Decode);
}

size_t Utf16ToChar(char* dst, size_t dstSize, const char16_t* src)
{
    return transformString(dst, dstSize, CharEncode, src, Utf16Decode);
}

size_t Utf16ToWideChar(wchar_t* dst, size_t dstSize, const char16_t* src)
{
    return transformString(dst, dstSize, WideCharEncode, src, Utf16Decode);
}

size_t Utf32ToUtf8(char8_t* dst, size_t dstSize, const char32_t* src)
{
    return transformString(dst, dstSize, Utf8Encode, src, Utf32Decode);
}

size_t Utf32ToUtf16(char16_t* dst, size_t dstSize, const char32_t* src)
{
    return transformString(dst, dstSize, Utf16Encode, src, Utf32Decode);
}

size_t Utf32ToUtf32(char32_t* dst, size_t dstSize, const char32_t* src)
{
    return transformString(dst, dstSize, Utf32Encode, src, Utf32Decode);
}

size_t Utf32ToChar(char* dst, size_t dstSize, const char32_t* src)
{
    return transformString(dst, dstSize, CharEncode, src, Utf32Decode);
}

size_t Utf32ToWideChar(wchar_t* dst, size_t dstSize, const char32_t* src)
{
    return transformString(dst, dstSize, WideCharEncode, src, Utf32Decode);
}

size_t CharToUtf8(char8_t* dst, size_t dstSize, const char* src)
{
    return transformString(dst, dstSize, Utf8Encode, src, CharDecode);
}

size_t CharToUtf16(char16_t* dst, size_t dstSize, const char* src)
{
    return transformString(dst, dstSize, Utf16Encode, src, CharDecode);
}

size_t CharToUtf32(char32_t* dst, size_t dstSize, const char* src)
{
    return transformString(dst, dstSize, Utf32Encode, src, CharDecode);
}

size_t CharToChar(char* dst, size_t dstSize, const char* src)
{
    return transformString(dst, dstSize, CharEncode, src, CharDecode);
}

size_t CharToWideChar(wchar_t* dst, size_t dstSize, const char* src)
{
    return transformString(dst, dstSize, WideCharEncode, src, CharDecode);
}

size_t WideCharToUtf8(char8_t* dst, size_t dstSize, const wchar_t* src)
{
    return transformString(dst, dstSize, Utf8Encode, src, WideCharDecode);
}

size_t WideCharToUtf16(char16_t* dst, size_t dstSize, const wchar_t* src)
{
    return transformString(dst, dstSize, Utf16Encode, src, WideCharDecode);
}

size_t WideCharToUtf32(char32_t* dst, size_t dstSize, const wchar_t* src)
{
    return transformString(dst, dstSize, Utf32Encode, src, WideCharDecode);
}

size_t WideCharToChar(char* dst, size_t dstSize, const wchar_t* src)
{
    return transformString(dst, dstSize, CharEncode, src, WideCharDecode);
}

size_t WideCharToWideChar(wchar_t* dst, size_t dstSize, const wchar_t* src)
{
    return transformString(dst, dstSize, WideCharEncode, src, WideCharDecode);
}

} //namespace qre
