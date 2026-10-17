//
//  float4.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <qre/math/float4.h>

namespace qre
{
namespace math
{

// Interleave 4 Vec4f structs (AoS) into one Vec4fx4 (SoA).
// Each group of 4 consecutive src elements is packed into a single dst element.
// count must be a multiple of 4.
void Float4Interleave(Vec4fx4* dst, const Vec4f src[], size_t count)
{
    QRE_ASSERT(dst != nullptr);
    QRE_ASSERT(src != nullptr);
    QRE_ASSERT(qre::IsAligned(count, 4));

    for (size_t i = 0; i < count; i += 4)
    {
        // Load one row (4 floats) from each of the 4 source vectors.
        const Float4 r0c0 = Float4::LoadUnaligned(&src[0].x);
        const Float4 r1c0 = Float4::LoadUnaligned(&src[1].x);
        const Float4 r2c0 = Float4::LoadUnaligned(&src[2].x);
        const Float4 r3c0 = Float4::LoadUnaligned(&src[3].x);

        Float4::StoreInterleaved(&dst->x, r0c0, r1c0, r2c0, r3c0);

        src += 4;
        dst += 1;
    }
}

// Interleave 4 Affine3f structs (AoS) into one Affine3fx4 (SoA).
// Each of the 3 matrix rows is interleaved separately across the 4 source transforms.
// count must be a multiple of 4.
void Float4Interleave(Affine3fx4* dst, const Affine3f src[], size_t count)
{
    QRE_ASSERT(dst != nullptr);
    QRE_ASSERT(src != nullptr);
    QRE_ASSERT(qre::IsAligned(count, 4));

    for (size_t i = 0; i < count; i += 4)
    {
        // Load each row of the 3x4 linear part from all 4 source transforms.
        const Float4 r0c0 = Float4::LoadUnaligned(&src[0].l.m[0].x);
        const Float4 r0c1 = Float4::LoadUnaligned(&src[0].l.m[1].y);
        const Float4 r0c2 = Float4::LoadUnaligned(&src[0].l.m[2].z);
        const Float4 r1c0 = Float4::LoadUnaligned(&src[1].l.m[0].x);
        const Float4 r1c1 = Float4::LoadUnaligned(&src[1].l.m[1].y);
        const Float4 r1c2 = Float4::LoadUnaligned(&src[1].l.m[2].z);
        const Float4 r2c0 = Float4::LoadUnaligned(&src[2].l.m[0].x);
        const Float4 r2c1 = Float4::LoadUnaligned(&src[2].l.m[1].y);
        const Float4 r2c2 = Float4::LoadUnaligned(&src[2].l.m[2].z);
        const Float4 r3c0 = Float4::LoadUnaligned(&src[3].l.m[0].x);
        const Float4 r3c1 = Float4::LoadUnaligned(&src[3].l.m[1].y);
        const Float4 r3c2 = Float4::LoadUnaligned(&src[3].l.m[2].z);

        Float4::StoreInterleaved(&dst->l.m[0].x, r0c0, r1c0, r2c0, r3c0);
        Float4::StoreInterleaved(&dst->l.m[1].y, r0c1, r1c1, r2c1, r3c1);
        Float4::StoreInterleaved(&dst->l.m[2].z, r0c2, r1c2, r2c2, r3c2);

        src += 4;
        dst += 1;
    }
}

// Interleave 4 Mat4f structs (AoS) into one Mat4fx4 (SoA).
// All 4 rows of each 4x4 matrix are interleaved across the 4 source matrices.
// count must be a multiple of 4.
void Float4Interleave(Mat4fx4* dst, const Mat4f src[], size_t count)
{
    QRE_ASSERT(dst != nullptr);
    QRE_ASSERT(src != nullptr);
    QRE_ASSERT(qre::IsAligned(count, 4));

    for (size_t i = 0; i < count; i += 4)
    {
        // Load each of the 4 rows from all 4 source matrices.
        const Float4 r0c0 = Float4::LoadUnaligned(&src[0].m[0].x);
        const Float4 r0c1 = Float4::LoadUnaligned(&src[0].m[1].x);
        const Float4 r0c2 = Float4::LoadUnaligned(&src[0].m[2].x);
        const Float4 r0c3 = Float4::LoadUnaligned(&src[0].m[3].x);
        const Float4 r1c0 = Float4::LoadUnaligned(&src[1].m[0].x);
        const Float4 r1c1 = Float4::LoadUnaligned(&src[1].m[1].x);
        const Float4 r1c2 = Float4::LoadUnaligned(&src[1].m[2].x);
        const Float4 r1c3 = Float4::LoadUnaligned(&src[1].m[3].x);
        const Float4 r2c0 = Float4::LoadUnaligned(&src[2].m[0].x);
        const Float4 r2c1 = Float4::LoadUnaligned(&src[2].m[1].x);
        const Float4 r2c2 = Float4::LoadUnaligned(&src[2].m[2].x);
        const Float4 r2c3 = Float4::LoadUnaligned(&src[2].m[3].x);
        const Float4 r3c0 = Float4::LoadUnaligned(&src[3].m[0].x);
        const Float4 r3c1 = Float4::LoadUnaligned(&src[3].m[1].x);
        const Float4 r3c2 = Float4::LoadUnaligned(&src[3].m[2].x);
        const Float4 r3c3 = Float4::LoadUnaligned(&src[3].m[3].x);

        Float4::StoreInterleaved(&dst->m[0].x, r0c0, r1c0, r2c0, r3c0);
        Float4::StoreInterleaved(&dst->m[1].x, r0c1, r1c1, r2c1, r3c1);
        Float4::StoreInterleaved(&dst->m[2].x, r0c2, r1c2, r2c2, r3c2);
        Float4::StoreInterleaved(&dst->m[3].x, r0c3, r1c3, r2c3, r3c3);

        src += 4;
        dst += 1;
    }
}

// Unpacks 4 RGBA8 pixels into SoA RGBA32F pixels, i.e.: (RRRR, GGGG, BBBB, AAAA).
Vec4fx4 UnpackUnorm8x16(const uint8_t* src)
{
    constexpr float unorm8DecodeScale = 1.0f / UINT8_MAX;
    Vec4fx4 result;

#if QRE_FLOAT4_SSE
    __m128i shuffle0 = _mm_set_epi8(-1, -1, -1, 12, -1, -1, -1, 8, -1, -1, -1, 4, -1, -1, -1, 0);
    __m128i shuffle1 = _mm_set_epi8(-1, -1, -1, 13, -1, -1, -1, 9, -1, -1, -1, 5, -1, -1, -1, 1);
    __m128i shuffle2 = _mm_set_epi8(-1, -1, -1, 14, -1, -1, -1, 10, -1, -1, -1, 6, -1, -1, -1, 2);
    __m128i shuffle3 = _mm_set_epi8(-1, -1, -1, 15, -1, -1, -1, 11, -1, -1, -1, 7, -1, -1, -1, 3);
    __m128 scale = _mm_set1_ps(unorm8DecodeScale);

    __m128i block = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src));
    __m128i r = _mm_shuffle_epi8(block, shuffle0);
    __m128i g = _mm_shuffle_epi8(block, shuffle1);
    __m128i b = _mm_shuffle_epi8(block, shuffle2);
    __m128i a = _mm_shuffle_epi8(block, shuffle3);

    __m128 rf = _mm_cvtepi32_ps(r);
    __m128 gf = _mm_cvtepi32_ps(g);
    __m128 bf = _mm_cvtepi32_ps(b);
    __m128 af = _mm_cvtepi32_ps(a);

    result.x = _mm_mul_ps(rf, scale);
    result.y = _mm_mul_ps(gf, scale);
    result.z = _mm_mul_ps(bf, scale);
    result.w = _mm_mul_ps(af, scale);
#elif QRE_FLOAT4_NEON
    float32x4_t scale = vdupq_n_f32(unorm8DecodeScale);
    uint8x16_t valub = vld1q_u8(src);

    uint16x8x2_t valuh;
    valuh.val[0] = vmovl_u8(vget_low_u8(valub));
    valuh.val[1] = vmovl_high_u8(valub);

    uint32x4x4_t valuw;
    valuw.val[0] = vmovl_u16(vget_low_u16(valuh.val[0]));
    valuw.val[1] = vmovl_high_u16(valuh.val[0]);
    valuw.val[2] = vmovl_u16(vget_low_u16(valuh.val[1]));
    valuw.val[3] = vmovl_high_u16(valuh.val[1]);

    float32x4x4_t val;
    val.val[0] = vcvtq_f32_u32(valuw.val[0]);
    val.val[1] = vcvtq_f32_u32(valuw.val[1]);
    val.val[2] = vcvtq_f32_u32(valuw.val[2]);
    val.val[3] = vcvtq_f32_u32(valuw.val[3]);

    val.val[0] = vmulq_f32(val.val[0], scale);
    val.val[1] = vmulq_f32(val.val[1], scale);
    val.val[2] = vmulq_f32(val.val[2], scale);
    val.val[3] = vmulq_f32(val.val[3], scale);

    float32x4x2_t t0 = vtrnq_f32(val.val[0], val.val[1]);
    float32x4x2_t t1 = vtrnq_f32(val.val[2], val.val[3]);
    float32x4x2_t t2 = vuzpq_f32(t0.val[0], t1.val[0]);
    float32x4x2_t t3 = vuzpq_f32(t0.val[1], t1.val[1]);

    result.x.v = t2.val[0];
    result.y.v = t2.val[1];
    result.z.v = t3.val[0];
    result.w.v = t3.val[1];
#else
    Float4 scale(unorm8DecodeScale);
    result.x = Float4(src[0], src[4], src[8], src[12]) * scale;
    result.y = Float4(src[1], src[5], src[9], src[13]) * scale;
    result.z = Float4(src[2], src[6], src[10], src[14]) * scale;
    result.w = Float4(src[3], src[7], src[11], src[15]) * scale;
#endif

    return result;
}

// Packs four SoA RGBA32F pixels into 4 RGBA8 pixels
void PackUnorm8x16(uint8_t* dst, Vec4fx4 val)
{
    constexpr float unorm8EncodeScale = float(UINT8_MAX);

#if QRE_FLOAT4_SSE
    __m128 scale = _mm_set1_ps(unorm8EncodeScale);
    __m128i shuffle = _mm_set_epi8(15, 11, 7, 3, 14, 10, 6, 2, 13, 9, 5, 1, 12, 8, 4, 0);

    __m128 rf = _mm_round_ps(_mm_mul_ps(val.x.v, scale), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    __m128 gf = _mm_round_ps(_mm_mul_ps(val.y.v, scale), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    __m128 bf = _mm_round_ps(_mm_mul_ps(val.z.v, scale), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    __m128 af = _mm_round_ps(_mm_mul_ps(val.w.v, scale), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);

    __m128i r = _mm_cvtps_epi32(rf);
    __m128i g = _mm_cvtps_epi32(gf);
    __m128i b = _mm_cvtps_epi32(bf);
    __m128i a = _mm_cvtps_epi32(af);

    __m128i rg = _mm_packus_epi32(r, g);
    __m128i ba = _mm_packus_epi32(b, a);
    __m128i block = _mm_shuffle_epi8(_mm_packus_epi16(rg, ba), shuffle);

    _mm_store_si128(reinterpret_cast<__m128i*>(dst), block);
#elif QRE_FLOAT4_NEON
    float32x4_t scale = vdupq_n_f32(unorm8EncodeScale);

    float32x4x2_t t0 = vtrnq_f32(val.x.v, val.y.v);
    float32x4x2_t t1 = vtrnq_f32(val.z.v, val.w.v);
    float32x4x2_t t2 = vuzpq_f32(t0.val[0], t1.val[0]);
    float32x4x2_t t3 = vuzpq_f32(t0.val[1], t1.val[1]);

    uint32x4x4_t valu;
    valu.val[0] = vcvtnq_u32_f32(vmulq_f32(t2.val[0], scale));
    valu.val[1] = vcvtnq_u32_f32(vmulq_f32(t2.val[1], scale));
    valu.val[2] = vcvtnq_u32_f32(vmulq_f32(t3.val[0], scale));
    valu.val[3] = vcvtnq_u32_f32(vmulq_f32(t3.val[1], scale));

    uint16x8x2_t valuh;
    valuh.val[0] = vmovn_high_u32(vmovn_u32(valu.val[0]), valu.val[1]);
    valuh.val[1] = vmovn_high_u32(vmovn_u32(valu.val[2]), valu.val[3]);

    uint8x16_t valub = vmovn_high_u16(vmovn_u16(valuh.val[0]), valuh.val[1]);
    vst1q_u8(dst, valub);
#else
    dst[0] = uint8_t(math::lround(val.x.v[0] * unorm8EncodeScale));
    dst[1] = uint8_t(math::lround(val.y.v[0] * unorm8EncodeScale));
    dst[2] = uint8_t(math::lround(val.z.v[0] * unorm8EncodeScale));
    dst[3] = uint8_t(math::lround(val.w.v[0] * unorm8EncodeScale));
    dst[4] = uint8_t(math::lround(val.x.v[1] * unorm8EncodeScale));
    dst[5] = uint8_t(math::lround(val.y.v[1] * unorm8EncodeScale));
    dst[6] = uint8_t(math::lround(val.z.v[1] * unorm8EncodeScale));
    dst[7] = uint8_t(math::lround(val.w.v[1] * unorm8EncodeScale));
    dst[8] = uint8_t(math::lround(val.x.v[2] * unorm8EncodeScale));
    dst[9] = uint8_t(math::lround(val.y.v[2] * unorm8EncodeScale));
    dst[10] = uint8_t(math::lround(val.z.v[2] * unorm8EncodeScale));
    dst[11] = uint8_t(math::lround(val.w.v[2] * unorm8EncodeScale));
    dst[12] = uint8_t(math::lround(val.x.v[3] * unorm8EncodeScale));
    dst[13] = uint8_t(math::lround(val.y.v[3] * unorm8EncodeScale));
    dst[14] = uint8_t(math::lround(val.z.v[3] * unorm8EncodeScale));
    dst[15] = uint8_t(math::lround(val.w.v[3] * unorm8EncodeScale));
#endif
}

} // namespace math
} // namespace qre
