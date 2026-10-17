//
//  float4.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
/**
 * @file
 * @brief SIMD float vector utilities.
 *
 * Provides the @c Float4 type for 4‑wide SIMD float operations and the
 * @c Bool32x4 type for SIMD boolean results. The API includes arithmetic,
 * comparison, selection, and utility functions that work across SSE,
 * NEON, and scalar fallback implementations.
 */
#ifndef QRE_FLOAT4_H
#define QRE_FLOAT4_H

#include <qre/math/vecmath.h>
#include <qre/memory/align.h>

// define QRE_FLOAT4_SCALAR to 1 if you suspect bugs in SIMD code
#ifndef QRE_FLOAT4_SCALAR
#    define QRE_FLOAT4_SCALAR 0
#endif

#if QRE_FLOAT4_SCALAR
#    define QRE_FLOAT4_SSE  0
#    define QRE_FLOAT4_NEON 0
#else
#    if QRE_HAS_SSE
#        define QRE_FLOAT4_SSE  1
#        define QRE_FLOAT4_NEON 0
#    elif QRE_HAS_NEON
#        define QRE_FLOAT4_SSE  0
#        define QRE_FLOAT4_NEON 1
#    else
#        define QRE_FLOAT4_SSE  0
#        define QRE_FLOAT4_NEON 0
#    endif
#endif

namespace qre
{
namespace math
{

/**
 * @brief SIMD float vector type (4 floats) with platform‑specific implementations.
 *
 * This class encapsulates a 4‑component float vector and provides arithmetic
 * operators, component splatting, loading/storing, and various utility
 * functions. It works with SSE, NEON, or scalar code paths depending on the
 * build configuration.
 *
 * @note The class is deliberately lightweight; most operations are inlined
 * and map directly to the underlying SIMD intrinsics.
 */
struct alignas(16) Float4
{
#if QRE_FLOAT4_SSE
    __m128 v;

    inline Float4(__m128 v_)
        : v(v_)
    {
    }
#elif QRE_FLOAT4_NEON
    float32x4_t v;

    inline Float4(float32x4_t v_)
        : v(v_)
    {
    }
#else
    float v[4];
#endif

    Float4() = default;
    Float4(const Float4&) = default;

    Float4& operator=(const Float4&) = default;

    /**
 * @brief Constructs a @c Float4 with all components set to @p v_.
 *
 * @param v_ The value to broadcast to all four components.
 */
    explicit Float4(float v_);
    /**
 * @brief Constructs a @c Float4 from four individual component values.
 *
 * @param x Component 0.
 * @param y Component 1.
 * @param z Component 2.
 * @param w Component 3.
 */
    Float4(float x, float y, float z, float w);

    /**
 * @brief Adds @p rhs component‑wise to this vector.
 *
 * @param rhs Right‑hand side operand.
 * @return Reference to this vector after addition.
 */
    Float4 operator+=(const Float4& rhs);
    /**
 * @brief Subtracts @p rhs component‑wise from this vector.
 *
 * @param rhs Right‑hand side operand.
 * @return Reference to this vector after subtraction.
 */
    Float4 operator-=(const Float4& rhs);
    /**
 * @brief Multiplies this vector component‑wise by @p rhs.
 *
 * @param rhs Right‑hand side operand.
 * @return Reference to this vector after multiplication.
 */
    Float4 operator*=(const Float4& rhs);
    /**
 * @brief Divides this vector component‑wise by @p rhs.
 *
 * @param rhs Right‑hand side operand.
 * @return Reference to this vector after division.
 */
    Float4 operator/=(const Float4& rhs);

    /**
 * @brief Returns a vector with all components equal to the X component.
 *
 * @return A new @c Float4 where every lane contains the original X value.
 */
    Float4 SplatX() const;
    /**
 * @brief Returns a vector with all components equal to the Y component.
 *
 * @return A new @c Float4 where every lane contains the original Y value.
 */
    Float4 SplatY() const;
    /**
 * @brief Returns a vector with all components equal to the Z component.
 *
 * @return A new @c Float4 where every lane contains the original Z value.
 */
    Float4 SplatZ() const;
    /**
 * @brief Returns a vector with all components equal to the W component.
 *
 * @return A new @c Float4 where every lane contains the original W value.
 */
    Float4 SplatW() const;

    // unaligned load and store
    /**
 * @brief Loads a @c Float4 from an unaligned memory address.
 *
 * @param addr Pointer to the source data (must be at least 16 bytes).
 * @return Loaded @c Float4 value.
 *
 * @note This function handles both aligned and unaligned addresses safely.
 */
    static Float4 LoadUnaligned(const void*);
    /**
 * @brief Stores this @c Float4 to an unaligned memory address.
 *
 * @param addr Destination pointer (must be at least 16 bytes).
 *
 * @note This function handles both aligned and unaligned destinations safely.
 */
    void StoreUnaligned(void*) const;

    // Interleave (transpose) and store 4 Float4s, i.e.:
    //
    // xyzw    xxxx
    // xyzw -> yyyy
    // xyzw    zzzz
    // xyzw    wwww
    //
    /**
 * @brief Stores four @c Float4 values interleaved (transpose) into memory.
 *
 * The resulting layout is:
 * @code
 * dst[0..3]   = v0.x, v1.x, v2.x, v3.x
 * dst[4..7]   = v0.y, v1.y, v2.y, v3.y
 * dst[8..11]  = v0.z, v1.z, v2.z, v3.z
 * dst[12..15] = v0.w, v1.w, v2.w, v3.w
 * @endcode
 *
 * @param dst Destination pointer (must be 16‑byte aligned).
 * @param v0 First vector.
 * @param v1 Second vector.
 * @param v2 Third vector.
 * @param v3 Fourth vector.
 */
    static void StoreInterleaved(Float4* dst, Float4 v0, Float4 v1, Float4 v2, Float4 v3);
};

/**
 * @brief Result type for SIMD float comparisons.
 *
 * Not intended for storage or branching; used with `select()`, `any()`, and `all()`.
 */
// (*: with the exception of Store8x4)
/**
 * @brief SIMD boolean vector type (4 × 32‑bit booleans).
 *
 * Used as the result of comparison operations on @c Float4. The type
 * provides logical operators and utilities for extracting the boolean
 * mask.
 *
 * @note The underlying representation depends on the SIMD backend.
 */
struct alignas(16) Bool32x4
{
#if QRE_FLOAT4_SSE
    __m128 v;
#elif QRE_FLOAT4_NEON
    uint32x4_t v;
#else
    uint32_t v[4];
#endif
    Bool32x4() = default;
    /**
 * @brief Constructs a @c Bool32x4 with all lanes set to @p b.
 *
 * @param b Value to broadcast to all four lanes (true → 1, false → 0).
 */
    Bool32x4(bool);

    // Stores either 0 or 1 to dst[i] if lane i is true.
    // dst must be 4-byte aligned.
    /**
 * @brief Stores the boolean mask as eight‑bit values.
 *
 * Each lane is written as @c 0 or @c 1 to @p dst. The destination must be
 * 4‑byte aligned.
 *
 * @param dst Destination buffer (must be at least 4 bytes and aligned).
 */
    void Store8x4(uint8_t* dst) const;
};

inline Bool32x4::Bool32x4(bool b)
{
#if QRE_FLOAT4_SSE
    v = _mm_setzero_ps();
    if (b)
    {
        // using integer compare as it is slightly faster than float compare
        v = _mm_castsi128_ps(_mm_cmpeq_epi32(_mm_castps_si128(v), _mm_castps_si128(v)));
    }
#elif QRE_FLOAT4_NEON
    uint8x16_t bv = vdupq_n_u8(b);
    v = vreinterpretq_u32_u8(vtstq_u8(bv, bv));
#else
    v[0] = uint32_t(b);
    v[1] = uint32_t(b);
    v[2] = uint32_t(b);
    v[3] = uint32_t(b);
#endif
}

inline Bool32x4 operator&&(const Bool32x4& lhs, const Bool32x4& rhs)
{
    Bool32x4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_and_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    r.v = vandq_u32(lhs.v, rhs.v);
#else
    r.v[0] = lhs.v[0] && rhs.v[0];
    r.v[1] = lhs.v[1] && rhs.v[1];
    r.v[2] = lhs.v[2] && rhs.v[2];
    r.v[3] = lhs.v[3] && rhs.v[3];
#endif
    return r;
}

inline Bool32x4 operator||(const Bool32x4& lhs, const Bool32x4& rhs)
{
    Bool32x4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_or_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    r.v = vorrq_u32(lhs.v, rhs.v);
#else
    r.v[0] = lhs.v[0] || rhs.v[0];
    r.v[1] = lhs.v[1] || rhs.v[1];
    r.v[2] = lhs.v[2] || rhs.v[2];
    r.v[3] = lhs.v[3] || rhs.v[3];
#endif
    return r;
}

inline void Bool32x4::Store8x4(uint8_t* dst) const
{
    QRE_ASSERT(dst != nullptr);
    QRE_ASSERT(IsAligned(dst, 4));

#if QRE_FLOAT4_SSE
    int mask = _mm_movemask_ps(v);
    mask *= 0x00204081;
    mask &= 0x01010101;
    *reinterpret_cast<int*>(dst) = mask;
#elif QRE_FLOAT4_NEON
    uint32x4_t sign = vshrq_n_u32(v, 31);
    uint16x8_t v16 = vuzp1q_u16(vreinterpretq_u16_u32(sign), vreinterpretq_u16_u32(sign));
    uint8x8_t v8 = vmovn_u16(v16);
    uint32_t mask = vget_lane_u32(vreinterpret_u32_u8(v8), 0);
    *reinterpret_cast<uint32_t*>(dst) = mask;
#else
    dst[0] = static_cast<uint8_t>(v[0]);
    dst[1] = static_cast<uint8_t>(v[1]);
    dst[2] = static_cast<uint8_t>(v[2]);
    dst[3] = static_cast<uint8_t>(v[3]);
#endif
}

inline bool operator==(const Bool32x4& lhs, const Bool32x4& rhs)
{
#if QRE_FLOAT4_SSE
    return (_mm_movemask_ps(_mm_cmpeq_ps(lhs.v, rhs.v)) & 0xff) == 0xf;
#elif QRE_FLOAT4_NEON
    return vminvq_u32(vceqq_f32(lhs.v, rhs.v)) != 0;
#else
    return (lhs.v[0] == rhs.v[0]) && (lhs.v[1] == rhs.v[1]) && (lhs.v[2] == rhs.v[2]) && (lhs.v[3] == rhs.v[3]);
#endif
}

inline bool operator!=(const Bool32x4& lhs, const Bool32x4& rhs)
{
#if QRE_FLOAT4_SSE
    return _mm_movemask_ps(_mm_cmpneq_ps(lhs.v, rhs.v)) != 0;
#elif QRE_FLOAT4_NEON
    return vminvq_u32(vceqq_f32(lhs.v, rhs.v)) == 0;
#else
    return (lhs.v[0] != rhs.v[0]) || (lhs.v[1] != rhs.v[1]) || (lhs.v[2] != rhs.v[2]) || (lhs.v[3] != rhs.v[3]);
#endif
}

// Not sure if this is a good idea. Might be better to require the ! before any()/all().
inline Bool32x4 operator!(const Bool32x4& cmp)
{
    Bool32x4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_cmpord_ps(cmp.v, cmp.v);
#elif QRE_FLOAT4_NEON
    r.v = vmvnq_u32(cmp.v);
#else
    r.v[0] = !cmp.v[0];
    r.v[1] = !cmp.v[1];
    r.v[2] = !cmp.v[2];
    r.v[3] = !cmp.v[3];
#endif
    return r;
}

inline Float4::Float4(float v_)
#ifndef _M_ARM64
    : v{ v_, v_, v_, v_ }
#endif
{
#ifdef _M_ARM64
    v = vdupq_n_f32(v_);
#endif
}

inline Float4::Float4(float x, float y, float z, float w)
#ifndef _M_ARM64
    : v{ x, y, z, w }
#endif
{
#ifdef _M_ARM64
    v = vdupq_n_f32(x);
    v = vsetq_lane_f32(y, v, 1);
    v = vsetq_lane_f32(z, v, 2);
    v = vsetq_lane_f32(w, v, 3);
#endif
}

inline Float4 Float4::operator+=(const Float4& rhs)
{
#if QRE_FLOAT4_SSE
    v = _mm_add_ps(v, rhs.v);
#elif QRE_FLOAT4_NEON
    v = vaddq_f32(v, rhs.v);
#else
    v[0] += rhs.v[0];
    v[1] += rhs.v[1];
    v[2] += rhs.v[2];
    v[3] += rhs.v[3];
#endif

    return *this;
}

inline Float4 Float4::operator-=(const Float4& rhs)
{
#if QRE_FLOAT4_SSE
    v = _mm_sub_ps(v, rhs.v);
#elif QRE_FLOAT4_NEON
    v = vsubq_f32(v, rhs.v);
#else
    v[0] -= rhs.v[0];
    v[1] -= rhs.v[1];
    v[2] -= rhs.v[2];
    v[3] -= rhs.v[3];
#endif

    return *this;
}

inline Float4 Float4::operator*=(const Float4& rhs)
{
#if QRE_FLOAT4_SSE
    v = _mm_mul_ps(v, rhs.v);
#elif QRE_FLOAT4_NEON
    v = vmulq_f32(v, rhs.v);
#else
    v[0] *= rhs.v[0];
    v[1] *= rhs.v[1];
    v[2] *= rhs.v[2];
    v[3] *= rhs.v[3];
#endif

    return *this;
}

inline Float4 Float4::operator/=(const Float4& rhs)
{
#if QRE_FLOAT4_SSE
    v = _mm_div_ps(v, rhs.v);
#elif QRE_FLOAT4_NEON
    v = vdivq_f32(v, rhs.v);
#else
    v[0] /= rhs.v[0];
    v[1] /= rhs.v[1];
    v[2] /= rhs.v[2];
    v[3] /= rhs.v[3];
#endif

    return *this;
}

inline Float4 Float4::SplatX() const
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_shuffle_ps(v, v, 0x00);
#elif QRE_FLOAT4_NEON
    r.v = vdupq_laneq_f32(v, 0);
#else
    r.v[0] = v[0];
    r.v[1] = v[0];
    r.v[2] = v[0];
    r.v[3] = v[0];
#endif
    return r;
}

inline Float4 Float4::SplatY() const
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_shuffle_ps(v, v, 0x55);
#elif QRE_FLOAT4_NEON
    r.v = vdupq_laneq_f32(v, 1);
#else
    r.v[0] = v[1];
    r.v[1] = v[1];
    r.v[2] = v[1];
    r.v[3] = v[1];
#endif
    return r;
}

inline Float4 Float4::SplatZ() const
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_shuffle_ps(v, v, 0xaa);
#elif QRE_FLOAT4_NEON
    r.v = vdupq_laneq_f32(v, 2);
#else
    r.v[0] = v[2];
    r.v[1] = v[2];
    r.v[2] = v[2];
    r.v[3] = v[2];
#endif
    return r;
}

inline Float4 Float4::SplatW() const
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_shuffle_ps(v, v, 0xff);
#elif QRE_FLOAT4_NEON
    r.v = vdupq_laneq_f32(v, 3);
#else
    r.v[0] = v[3];
    r.v[1] = v[3];
    r.v[2] = v[3];
    r.v[3] = v[3];
#endif
    return r;
}

inline Float4 Float4::LoadUnaligned(const void* addr)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_loadu_ps(static_cast<const float*>(addr));
#elif QRE_FLOAT4_NEON
    r.v = vld1q_f32(static_cast<const float32_t*>(addr));
#else
    memcpy(&r.v, addr, sizeof(r.v));
#endif

    return r;
}

inline void Float4::StoreUnaligned(void* addr) const
{
    QRE_ASSERT(addr != nullptr);

#if QRE_FLOAT4_SSE
    _mm_storeu_ps(static_cast<float*>(addr), v);
#elif QRE_FLOAT4_NEON
    vst1q_f32(static_cast<float32_t*>(addr), v);
#else
    memcpy(addr, &v, sizeof(v));
#endif
}

inline void Float4::StoreInterleaved(Float4* dst, Float4 v0, Float4 v1, Float4 v2, Float4 v3)
{
    QRE_ASSERT(dst != nullptr);
    float* dstf = reinterpret_cast<float*>(dst);

#if QRE_FLOAT4_SSE
    __m128 v0v = v0.v;
    __m128 v1v = v1.v;
    __m128 v2v = v2.v;
    __m128 v3v = v3.v;

    _MM_TRANSPOSE4_PS(v0v, v1v, v2v, v3v);

    _mm_store_ps(dstf + 0, v0v);
    _mm_store_ps(dstf + 4, v1v);
    _mm_store_ps(dstf + 8, v2v);
    _mm_store_ps(dstf + 12, v3v);
#elif QRE_FLOAT4_NEON
    float32x4x4_t v = { { v0.v, v1.v, v2.v, v3.v } };
    vst4q_f32(dstf, v);
#else
    dstf[0] = v0.v[0];
    dstf[1] = v1.v[0];
    dstf[2] = v2.v[0];
    dstf[3] = v3.v[0];
    dstf[4] = v0.v[1];
    dstf[5] = v1.v[1];
    dstf[6] = v2.v[1];
    dstf[7] = v3.v[1];
    dstf[8] = v0.v[2];
    dstf[9] = v1.v[2];
    dstf[10] = v2.v[2];
    dstf[11] = v3.v[2];
    dstf[12] = v0.v[3];
    dstf[13] = v1.v[3];
    dstf[14] = v2.v[3];
    dstf[15] = v3.v[3];
#endif
}

/**
 * @brief Adds two SIMD vectors component‑wise.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Result of @c lhs + @c rhs.
 */
inline Float4 operator+(const Float4& lhs, const Float4& rhs)
{
    return Float4(lhs) += rhs;
}

/**
 * @brief Subtracts the right operand from the left operand component‑wise.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Result of @c lhs - @c rhs.
 */
inline Float4 operator-(const Float4& lhs, const Float4& rhs)
{
    return Float4(lhs) -= rhs;
}

/**
 * @brief Multiplies two SIMD vectors component‑wise.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Result of @c lhs * @c rhs.
 */
inline Float4 operator*(const Float4& lhs, const Float4& rhs)
{
    return Float4(lhs) *= rhs;
}

/**
 * @brief Divides the left operand by the right operand component‑wise.
 *
 * @param lhs Numerator vector.
 * @param rhs Denominator vector.
 * @return Result of @c lhs / @c rhs.
 */
inline Float4 operator/(const Float4& lhs, const Float4& rhs)
{
    return Float4(lhs) /= rhs;
}

/**
 * @brief Negates all components of a SIMD vector.
 *
 * @param x Input vector.
 * @return Negated vector.
 */
inline Float4 operator-(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    __m128 mask = _mm_set1_ps(-0.0f);
    r.v = _mm_xor_ps(mask, x.v);
#elif QRE_FLOAT4_NEON
    r.v = vnegq_f32(x.v);
#else
    r.v[0] = -x.v[0];
    r.v[1] = -x.v[1];
    r.v[2] = -x.v[2];
    r.v[3] = -x.v[3];
#endif
    return r;
}

/**
 * @brief Component‑wise greater‑than comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs > @c rhs.
 */
inline Bool32x4 operator>(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmpgt_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vcgtq_f32(lhs.v, rhs.v);
#else
    cmp.v[0] = lhs.v[0] > rhs.v[0];
    cmp.v[1] = lhs.v[1] > rhs.v[1];
    cmp.v[2] = lhs.v[2] > rhs.v[2];
    cmp.v[3] = lhs.v[3] > rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Component‑wise greater‑than‑or‑equal comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs >= @c rhs.
 */
inline Bool32x4 operator>=(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmpge_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vcgeq_f32(lhs.v, rhs.v);
#else
    cmp.v[0] = lhs.v[0] >= rhs.v[0];
    cmp.v[1] = lhs.v[1] >= rhs.v[1];
    cmp.v[2] = lhs.v[2] >= rhs.v[2];
    cmp.v[3] = lhs.v[3] >= rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Component‑wise less‑than comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs < @c rhs.
 */
inline Bool32x4 operator<(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmplt_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vcltq_f32(lhs.v, rhs.v);
#else
    cmp.v[0] = lhs.v[0] < rhs.v[0];
    cmp.v[1] = lhs.v[1] < rhs.v[1];
    cmp.v[2] = lhs.v[2] < rhs.v[2];
    cmp.v[3] = lhs.v[3] < rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Component‑wise less‑than‑or‑equal comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs <= @c rhs.
 */
inline Bool32x4 operator<=(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmple_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vcleq_f32(lhs.v, rhs.v);
#else
    cmp.v[0] = lhs.v[0] <= rhs.v[0];
    cmp.v[1] = lhs.v[1] <= rhs.v[1];
    cmp.v[2] = lhs.v[2] <= rhs.v[2];
    cmp.v[3] = lhs.v[3] <= rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Component‑wise equality comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs == @c rhs.
 */
inline Bool32x4 operator==(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmpeq_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vceqq_f32(lhs.v, rhs.v);
#else
    cmp.v[0] = lhs.v[0] == rhs.v[0];
    cmp.v[1] = lhs.v[1] == rhs.v[1];
    cmp.v[2] = lhs.v[2] == rhs.v[2];
    cmp.v[3] = lhs.v[3] == rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Component‑wise inequality comparison.
 *
 * @param lhs Left‑hand operand.
 * @param rhs Right‑hand operand.
 * @return Boolean SIMD mask where each lane is true if @c lhs != @c rhs.
 */
inline Bool32x4 operator!=(const Float4& lhs, const Float4& rhs)
{
    Bool32x4 cmp;
#if QRE_FLOAT4_SSE
    cmp.v = _mm_cmpneq_ps(lhs.v, rhs.v);
#elif QRE_FLOAT4_NEON
    cmp.v = vmvnq_u32(vceqq_f32(lhs.v, rhs.v));
#else
    cmp.v[0] = lhs.v[0] != rhs.v[0];
    cmp.v[1] = lhs.v[1] != rhs.v[1];
    cmp.v[2] = lhs.v[2] != rhs.v[2];
    cmp.v[3] = lhs.v[3] != rhs.v[3];
#endif
    return cmp;
}

/**
 * @brief Selects components from @c consequent or @c alternative based on @c predicate.
 *
 * For each lane, if the corresponding predicate lane is true, the result takes the
 * component from @c consequent; otherwise it takes the component from @c alternative.
 *
 * @param predicate Boolean mask.
 * @param consequent Value to select when predicate is true.
 * @param alternative Value to select when predicate is false.
 * @return Selected SIMD vector.
 */
inline Float4 select(const Bool32x4& predicate, const Float4& consequent, const Float4& alternative)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_blendv_ps(alternative.v, consequent.v, predicate.v);
#elif QRE_FLOAT4_NEON
    r.v = vbslq_f32(predicate.v, consequent.v, alternative.v);
#else
    r.v[0] = predicate.v[0] ? consequent.v[0] : alternative.v[0];
    r.v[1] = predicate.v[1] ? consequent.v[1] : alternative.v[1];
    r.v[2] = predicate.v[2] ? consequent.v[2] : alternative.v[2];
    r.v[3] = predicate.v[3] ? consequent.v[3] : alternative.v[3];
#endif
    return r;
}

/**
 * @brief Returns true if any lane of @c cmp is true.
 *
 * @param cmp Boolean SIMD mask.
 * @return @c true if at least one lane is true, otherwise @c false.
 */
inline bool any(const Bool32x4& cmp)
{
#if QRE_FLOAT4_SSE
    return _mm_movemask_ps(cmp.v) != 0;
#elif QRE_FLOAT4_NEON
    return vmaxvq_u32(cmp.v) != 0;
#else
    return cmp.v[0] || cmp.v[1] || cmp.v[2] || cmp.v[3];
#endif
}

/**
 * @brief Returns true if all lanes of @c cmp are true.
 *
 * @param cmp Boolean SIMD mask.
 * @return @c true if every lane is true, otherwise @c false.
 */
inline bool all(const Bool32x4& cmp)
{
#if QRE_FLOAT4_SSE
    return (_mm_movemask_ps(cmp.v) & 0xff) == 0xf;
#elif QRE_FLOAT4_NEON
    return vminvq_u32(cmp.v) != 0;
#else
    return cmp.v[0] && cmp.v[1] && cmp.v[2] && cmp.v[3];
#endif
}

/**
 * @brief Returns a vector with the magnitude of @c mag and the sign of @c sgn.
 *
 * @param mag Magnitude vector.
 * @param sgn Sign vector.
 * @return Vector composed of @c mag's magnitude and @c sgn's sign.
 */
inline Float4 copysign(const Float4& mag, const Float4& sgn)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    __m128 mask = _mm_set1_ps(-0.0f);
    r.v = _mm_blendv_ps(mag.v, sgn.v, mask);
#elif QRE_FLOAT4_NEON
    uint32x4_t mask = vdupq_n_u32(0x80000000u);
    r.v = vbslq_f32(mask, sgn.v, mag.v);
#else
    r.v[0] = copysign(mag.v[0], sgn.v[0]);
    r.v[1] = copysign(mag.v[1], sgn.v[1]);
    r.v[2] = copysign(mag.v[2], sgn.v[2]);
    r.v[3] = copysign(mag.v[3], sgn.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise minimum.
 *
 * @param a First operand.
 * @param b Second operand.
 * @return Vector containing the minimum of each component.
 */
inline Float4 min(const Float4& a, const Float4& b)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_min_ps(a.v, b.v);
#elif QRE_FLOAT4_NEON
    r.v = vminq_f32(a.v, b.v);
#else
    r.v[0] = min(a.v[0], b.v[0]);
    r.v[1] = min(a.v[1], b.v[1]);
    r.v[2] = min(a.v[2], b.v[2]);
    r.v[3] = min(a.v[3], b.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise maximum.
 *
 * @param a First operand.
 * @param b Second operand.
 * @return Vector containing the maximum of each component.
 */
inline Float4 max(const Float4& a, const Float4& b)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_max_ps(a.v, b.v);
#elif QRE_FLOAT4_NEON
    r.v = vmaxq_f32(a.v, b.v);
#else
    r.v[0] = max(a.v[0], b.v[0]);
    r.v[1] = max(a.v[1], b.v[1]);
    r.v[2] = max(a.v[2], b.v[2]);
    r.v[3] = max(a.v[3], b.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise absolute value.
 *
 * @param x Input vector.
 * @return Vector with each component equal to @c |x|.
 */
inline Float4 abs(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    __m128 mask = _mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));
    r.v = _mm_and_ps(mask, x.v);
#elif QRE_FLOAT4_NEON
    r.v = vabsq_f32(x.v);
#else
    r.v[0] = abs(x.v[0]);
    r.v[1] = abs(x.v[1]);
    r.v[2] = abs(x.v[2]);
    r.v[3] = abs(x.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise negative absolute value.
 *
 * @param x Input vector.
 * @return Vector with each component equal to @c -|x|.
 */
inline Float4 nabs(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    __m128 mask = _mm_set1_ps(-0.0f);
    r.v = _mm_or_ps(mask, x.v);
#elif QRE_FLOAT4_NEON
    r.v = vnegq_f32(vabsq_f32(x.v));
#else
    r.v[0] = nabs(x.v[0]);
    r.v[1] = nabs(x.v[1]);
    r.v[2] = nabs(x.v[2]);
    r.v[3] = nabs(x.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise rounding to nearest integer.
 *
 * @param x Input vector.
 * @return Rounded vector.
 */
inline Float4 round(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_round_ps(x.v, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
#elif QRE_FLOAT4_NEON
    r.v = vrndnq_f32(x.v);
#else
    r.v[0] = round(x.v[0]);
    r.v[1] = round(x.v[1]);
    r.v[2] = round(x.v[2]);
    r.v[3] = round(x.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise floor operation.
 *
 * @param x Input vector.
 * @return Vector with each component rounded down.
 */
inline Float4 floor(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_round_ps(x.v, _MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC);
#elif QRE_FLOAT4_NEON
    r.v = vrndmq_f32(x.v);
#else
    r.v[0] = floor(x.v[0]);
    r.v[1] = floor(x.v[1]);
    r.v[2] = floor(x.v[2]);
    r.v[3] = floor(x.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise ceiling operation.
 *
 * @param x Input vector.
 * @return Vector with each component rounded up.
 */
inline Float4 ceil(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_round_ps(x.v, _MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC);
#elif QRE_FLOAT4_NEON
    r.v = vrndpq_f32(x.v);
#else
    r.v[0] = ceil(x.v[0]);
    r.v[1] = ceil(x.v[1]);
    r.v[2] = ceil(x.v[2]);
    r.v[3] = ceil(x.v[3]);
#endif
    return r;
}

/**
 * @brief Component‑wise square root.
 *
 * @param x Input vector.
 * @return Vector containing the square roots of each component.
 */
inline Float4 sqrt(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE
    r.v = _mm_sqrt_ps(x.v);
#elif QRE_FLOAT4_NEON
    r.v = vsqrtq_f32(x.v);
#else
    r.v[0] = sqrt(x.v[0]);
    r.v[1] = sqrt(x.v[1]);
    r.v[2] = sqrt(x.v[2]);
    r.v[3] = sqrt(x.v[3]);
#endif

    return r;
}

/**
 * @brief Component‑wise reciprocal square root.
 *
 * @param x Input vector.
 * @return Vector containing the reciprocal square roots of each component.
 *
 * @note Uses fast approximation when @c QRE_ENABLE_FAST_RSQRT is defined.
 */
inline Float4 rsqrt(const Float4& x)
{
    Float4 r;
#if QRE_FLOAT4_SSE && QRE_ENABLE_FAST_RSQRT
    __m128 x2 = _mm_mul_ps(x.v, _mm_set1_ps(0.5f));
    __m128 est = _mm_rsqrt_ps(x.v);                                                             // initial estimate
    r.v = _mm_mul_ps(est, _mm_sub_ps(_mm_set1_ps(1.5f), _mm_mul_ps(x2, _mm_mul_ps(est, est)))); // N-R step
#elif QRE_FLOAT4_NEON && QRE_ENABLE_FAST_RSQRT
    float32x4_t est = vrsqrteq_f32(x.v);                                         // initial estimate
    float32x4_t rsqrtx = vmulq_f32(est, vrsqrtsq_f32(vmulq_f32(est, est), x.v)); // N-R step
    r.v = rsqrtx;
#else
    r = Float4(1.0f) / sqrt(x);
#endif
    return r;
}

using Vec2fx4 = Vec2<Float4>;
using Vec3fx4 = Vec3<Float4>;
using Vec4fx4 = Vec4<Float4>;

using Mat2fx4 = Mat2<Float4>;
using Mat3fx4 = Mat3<Float4>;
using Mat4fx4 = Mat4<Float4>;

using Affine3fx4 = Affine3<Float4>;
using Point3fx4 = Point3<Float4>;
using Aabb3fx4 = Aabb3<Float4>;
using Quatfx4 = Quat<Float4>;

// Specialization of a Vec4<Float4> constructor that splats the members of a Vec4<float>.
// An optimization of the generic version. Functions the same.
template <>
template <>
inline Vec4<Float4>::Vec4(const Vec4<float>& v)
{
    Float4 v4 = Float4::LoadUnaligned(&v.x);
    x = v4.SplatX();
    y = v4.SplatY();
    z = v4.SplatZ();
    w = v4.SplatW();
}

// AoS->AoSoA conversion:
void Float4Interleave(Vec4fx4* dst, const Vec4f src[], size_t count);
void Float4Interleave(Affine3fx4* dst, const Affine3f src[], size_t count);
void Float4Interleave(Mat4fx4* dst, const Mat4f src[], size_t count);

// Unpacks 4 RGBA8 pixels into SoA RGBA32F pixels, i.e.: (RRRR, GGGG, BBBB, AAAA).
Vec4fx4 UnpackUnorm8x16(const uint8_t* src);

// Packs four SoA RGBA32F pixels into 4 RGBA8 pixels
void PackUnorm8x16(uint8_t* dst, Vec4fx4 val);

} // namespace math
} // namespace qre

#endif //QRE_FLOAT4_H
