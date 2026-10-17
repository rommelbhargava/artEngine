//
//  vecmath.inl
//  qre
//
//  Copyright (C) 2021-2024 Qualcomm Technologies, Inc.
//  SPDX-License-Identifier: LicenseRef-Qualcomm-Proprietary-TBD
//

namespace qre {
namespace math {

template <typename T>
inline T rsqrt(const T& x)
{
    return T(1) / sqrt(x);
}

#if QRE_ENABLE_FAST_RSQRT
inline float rsqrt(float x)
{
#   if defined(_M_X64) || defined(__x86_64__)
    float est    = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x))); // initial estimate
    float rsqrtx = est * 0.5f * (3.0f - x * est * est);        // N-R step
    return rsqrtx;
#   elif defined(_M_ARM64)
    float est    = vrsqrtes_f32(x);                        // initial estimate
    float rsqrtx = est * vrsqrtss_f32(est * est, x);       // N-R step
    return rsqrtx;
#   elif defined(__aarch64__)
    float est    = vrsqrtes_f32(x);                     // initial estimate
    float rsqrtx = est * vrsqrtss_f32(est * est, x);    // N-R step
    return rsqrtx;
#   else
    return 1.0f / sqrtf(x);
#   endif
}
#endif

template <typename T>
constexpr uint8_t collectSigns(const T& x0, const T& x1, const T& x2, const T& x3,
                               const T& x4, const T& x5, const T& x6, const T& x7)
{
    uint32_t mask = 0;
    mask |= uint32_t(x0 < T(0)) << 0;
    mask |= uint32_t(x1 < T(0)) << 1;
    mask |= uint32_t(x2 < T(0)) << 2;
    mask |= uint32_t(x3 < T(0)) << 3;
    mask |= uint32_t(x4 < T(0)) << 4;
    mask |= uint32_t(x5 < T(0)) << 5;
    mask |= uint32_t(x6 < T(0)) << 6;
    mask |= uint32_t(x7 < T(0)) << 7;
    return uint8_t(mask);
}

#if QRE_HAS_SSE || QRE_HAS_NEON
// SIMD overload for floats
inline uint8_t collectSigns(float x0,        float x1 = 0.0f, float x2 = 0.0f, float x3 = 0.0f,
                            float x4 = 0.0f, float x5 = 0.0f, float x6 = 0.0f, float x7 = 0.0f)
{
#   if QRE_HAS_SSE
    __m128 lo = _mm_set_ps(x3, x2, x1, x0);
    __m128 hi = _mm_set_ps(x7, x6, x5, x4);

    int maskLo = _mm_movemask_ps(lo);
    int maskHi = _mm_movemask_ps(hi);

    return uint8_t(maskLo | (maskHi << 4));
#   elif QRE_HAS_NEON
    float32x4_t lo = vdupq_n_f32(x0);
    lo = vsetq_lane_f32(x1, lo, 1);
    lo = vsetq_lane_f32(x2, lo, 2);
    lo = vsetq_lane_f32(x3, lo, 3);

    uint32x4_t loSign = vshrq_n_s32(lo, 31);
    constexpr uint32_t loMask[] = { 1, 2, 4, 8 };
    uint32x4_t loBits = vandq_u32(loSign, vld1q_u32(loMask));
    uint32_t lo8 = vaddvq_u32(loBits);

    float32x4_t hi = vdupq_n_f32(x4);
    hi = vsetq_lane_f32(x5, hi, 1);
    hi = vsetq_lane_f32(x6, hi, 2);
    hi = vsetq_lane_f32(x7, hi, 3);

    uint32x4_t hiSign = vshrq_n_s32(hi, 31);
    constexpr uint32_t hiMask[] = { 16, 32, 64, 128 };
    uint32x4_t hiBits = vandq_u32(hiSign, vld1q_u32(hiMask));
    uint32_t hi8 = vaddvq_u32(hiBits);

    return uint8_t(lo8 | hi8);
#   endif
}
#endif

template <typename T>
constexpr T min(const T& x, const T& y)
{
    return x < y ? x : y;
}

template <typename T>
constexpr T min(const T& x, const T& y, const T& z)
{
    return min(min(x, y), z);
}

template <typename T>
constexpr T max(const T& x, const T& y)
{
    return x > y ? x : y;
}

template <typename T>
constexpr T max(const T& x, const T& y, const T& z)
{
    return max(max(x, y), z);
}

template <typename T>
constexpr T mid(const T& x, const T& y, const T& z)
{
    return max(min(x, y), min(max(x, y), z));
}

template <typename T>
constexpr T select(bool predicate, const T& consequent, const T& alternative)
{
    return predicate ? consequent : alternative;
}

template <typename T>
inline T nabs(const T& x)
{
    return -abs(x);
}

template <typename T>
inline T signum(const T& x)
{
    return select(x == T(0), T(0), copysign(T(1), x));
}

template <typename T>
constexpr T clamp(const T& x, const T& mn, const T& mx)
{
    return min(max(x, mn), mx);
}

template <typename T>
constexpr T saturate(const T& x)
{
    return clamp(x, T(0), T(1));
}

template <typename T, typename U>
constexpr T lerp(const T& a, const T& b, const U& t)
{
    return a * (U(1) - t) + b * t;
}

template <typename T>
inline T frac(const T& x)
{
    return x - floor(x);
}

template <typename T>
constexpr Vec3<T> RgbToHsv(const Vec3<T>& rgb)
{
    T mn = min(rgb.r, rgb.g, rgb.b);
    T mx = max(rgb.r, rgb.g, rgb.b);

    T chroma = mx - mn;
    T v = mx;
    T s;
    T h;

    if (chroma == T(0))
    {
        h = T(0);
    }
    else if (mx == rgb.r)
    {
        h = (rgb.g - rgb.b) / chroma;
    }
    else if (mx == rgb.g)
    {
        h = T(2) + (rgb.b - rgb.r) / chroma;
    }
    else
    {
        h = T(4) + (rgb.r - rgb.g) / chroma;
    }

    h /= T(6);
    if (h < T(0))
    {
        h += T(1);
    }

    if (mx == T(0))
    {
        s = T(0);
    }
    else
    {
        s = chroma / mx;
    }

    return Vec3<T>(h, s, v);
}

template <typename T>
constexpr Vec3<T> HsvToRgb(const Vec3<T>& hsv)
{
    T h = hsv.x * T(6);
    T f = floor(h);

    T s = hsv.y;
    T v = hsv.z;
    T p = v * (T(1) - s);
    T q = v * (T(1) - s * f);
    T t = v * (T(1) - s * (T(1) - f));

    switch (int(f))
    {
    case 0:
        return Vec3<T>(v, t, p);
    case 1:
        return Vec3<T>(q, v, p);
    case 2:
        return Vec3<T>(p, v, t);
    case 3:
        return Vec3<T>(p, q, v);
    case 4:
        return Vec3<T>(t, p, v);
    case 5:
        return Vec3<T>(v, p, q);
    default:
        QRE_ERROR_MSG("Internal error in HsvToRgb");
    }
}

template <typename T>
template <typename U>
constexpr Vec2<T>::Vec2(const U& v)
    : x(T(v))
    , y(T(v))
{
}

template <typename T>
template <typename U>
constexpr Vec2<T>::Vec2(const U& x_, const U& y_)
    : x(T(x_))
    , y(T(y_))
{
}

template <typename T>
template <typename U>
constexpr Vec2<T>::Vec2(const Vec2<U>& v)
    : x(T(v.x))
    , y(T(v.y))
{
}

template <typename T>
constexpr T& Vec2<T>::operator[](size_t idx)
{
    QRE_ASSERT(idx < 2);
    return *(&x + idx);
}

template <typename T>
constexpr const T& Vec2<T>::operator[](size_t idx) const
{
    QRE_ASSERT(idx < 2);
    return *(&x + idx);
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator+=(const Vec2<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    return *this;
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator-=(const Vec2<T>& rhs)
{
    x -= rhs.x;
    y -= rhs.y;
    return *this;
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator*=(const Vec2<T>& rhs)
{
    x *= rhs.x;
    y *= rhs.y;
    return *this;
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator/=(const Vec2<T>& rhs)
{
    x /= rhs.x;
    y /= rhs.y;
    return *this;
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator*=(const T& rhs)
{
    x *= rhs;
    y *= rhs;
    return *this;
}

template <typename T>
constexpr Vec2<T>& Vec2<T>::operator/=(const T& rhs)
{
    x /= rhs;
    y /= rhs;
    return *this;
}

template <typename T>
constexpr auto operator==(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return lhs.x == rhs.x && lhs.y == rhs.y;
}

template <typename T>
constexpr auto operator!=(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return lhs.x != rhs.x || lhs.y != rhs.y;
}

template <typename T>
inline Vec2<T> Vec2<T>::Normalize() const
{
    return *this * rsqrt(LengthSq());
}

template <typename T>
inline Vec2<T> Vec2<T>::NormalizeSafe() const
{
    return select(*this == Vec2<T>(0), *this, Normalize());
}

template <typename T>
constexpr Vec2<T> Vec2<T>::Perp() const
{
    return Vec2<T>(-y, x);
}

template <typename T>
constexpr Vec2<T> Vec2<T>::XAxis()
{
    return Vec2<T>(1, 0);
}

template <typename T>
constexpr Vec2<T> Vec2<T>::YAxis()
{
    return Vec2<T>(0, 1);
}

template <typename T>
constexpr T Vec2<T>::LengthSq() const
{
    return dot(*this, *this);
}

template <typename T>
constexpr Vec2<T> operator+(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return Vec2<T>(lhs) += rhs;
}

template <typename T>
constexpr Vec2<T> operator-(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return Vec2<T>(lhs) -= rhs;
}

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const T& rhs)
{
    return Vec2<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return Vec2<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec2<T> operator*(const T& lhs, const Vec2<T>& rhs)
{
    return Vec2<T>(rhs) *= lhs;
}

template <typename T>
constexpr Vec2<T> operator/(const Vec2<T>& lhs, const T& rhs)
{
    return Vec2<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec2<T> operator/(const Vec2<T>& lhs, const Vec2<T>& rhs)
{
    return Vec2<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec2<T> operator-(const Vec2<T>& v)
{
    return Vec2<T>(-v.x, -v.y);
}

template <typename T>
constexpr Vec2<T> abs(const Vec2<T>& v)
{
    return Vec2<T>(abs(v.x), abs(v.y));
}

template <typename T>
constexpr Vec2<T> min(const Vec2<T>& a, const Vec2<T>& b)
{
    return Vec2<T>(min(a.x, b.x), min(a.y, b.y));
}

template <typename T>
constexpr Vec2<T> max(const Vec2<T>& a, const Vec2<T>& b)
{
    return Vec2<T>(max(a.x, b.x), max(a.y, b.y));
}

template <typename T>
constexpr T dot(const Vec2<T>& a, const Vec2<T>& b)
{
    return a.x * b.x + a.y * b.y;
}

template <typename T>
constexpr T cross(const Vec2<T>& a, const Vec2<T>& b)
{
    return a.x * b.y - a.y * b.x;
}

template <typename T>
constexpr auto operator==(const Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
}

template <typename T>
constexpr auto operator!=(const Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return lhs.x != rhs.x || lhs.y != rhs.y || lhs.z != rhs.z;
}

template <typename T>
constexpr Mat3<T> operator*(const Mat3<T>& lhs, const T& rhs)
{
    return Mat3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat3<T> operator*(const T& lhs, const Mat3<T>& rhs)
{
    return Mat3<T>(rhs) *= lhs;
}

template <typename T>
constexpr Vec3<T> operator*(const Mat3<T>& lhs, const Vec3<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y + lhs.m[2].x * rhs.z;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y + lhs.m[2].y * rhs.z;
    T z = lhs.m[0].z * rhs.x + lhs.m[1].z * rhs.y + lhs.m[2].z * rhs.z;
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const Mat3<T>& rhs)
{
    T x = rhs.m[0].x * lhs.x + rhs.m[0].y * lhs.y + rhs.m[0].z * lhs.z;
    T y = rhs.m[1].x * lhs.x + rhs.m[1].y * lhs.y + rhs.m[1].z * lhs.z;
    T z = rhs.m[2].x * lhs.x + rhs.m[2].y * lhs.y + rhs.m[2].z * lhs.z;
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr Vec3<T> operator+(const Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return Vec3<T>(lhs) += rhs;
}

template <typename T>
constexpr Vec3<T> operator-(const Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return Vec3<T>(lhs) -= rhs;
}

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const T& rhs)
{
    return Vec3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec3<T> operator*(const T& lhs, const Vec3<T>& rhs)
{
    return Vec3<T>(rhs) *= lhs;
}

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return Vec3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec3<T> operator/(const Vec3<T>& lhs, const T& rhs)
{
    return Vec3<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec3<T> operator/(Vec3<T>& lhs, const Vec3<T>& rhs)
{
    return Vec3<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec3<T> operator-(const Vec3<T>& v)
{
    return Vec3<T>(-v.x, -v.y, -v.z);
}

template <typename T>
constexpr Vec3<T> abs(const Vec3<T>& v)
{
    return Vec3<T>(abs(v.x), abs(v.y), abs(v.z));
}

template <typename T>
constexpr Vec3<T> min(const Vec3<T>& a, const Vec3<T>& b)
{
    return Vec3<T>(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z));
}

template <typename T>
constexpr Vec3<T> max(const Vec3<T>& a, const Vec3<T>& b)
{
    return Vec3<T>(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z));
}

template <typename T>
constexpr T dot(const Vec3<T>& a, const Vec3<T>& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

template <typename T>
constexpr Vec3<T> cross(const Vec3<T>& a, const Vec3<T>& b)
{
    T x = a.y * b.z - a.z * b.y;
    T y = a.z * b.x - a.x * b.z;
    T z = a.x * b.y - a.y * b.x;
    return Vec3<T>(x, y, z);
}

template<typename T>
constexpr Vec3<T> reflect(const Vec3<T>& incident, const Vec3<T>& normal)
{
    return incident - T(2) * normal * dot(incident, normal);
}

template <typename T>
constexpr auto operator==(const Point3<T>& lhs, const Point3<T>& rhs)
{
    return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
}

template <typename T>
constexpr auto operator!=(const Point3<T>& lhs, const Point3<T>& rhs)
{
    return lhs.x != rhs.x || lhs.y != rhs.y || lhs.z != rhs.z;
}

template <typename T>
constexpr Point3<T> abs(const Point3<T>& v)
{
    return Point3<T>(abs(v.x), abs(v.y), abs(v.z));
}

template <typename T>
constexpr Point3<T> operator*(const Mat3<T>& lhs, const Point3<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y + lhs.m[2].x * rhs.z;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y + lhs.m[2].y * rhs.z;
    T z = lhs.m[0].z * rhs.x + lhs.m[1].z * rhs.y + lhs.m[2].z * rhs.z;
    return Point3<T>(x, y, z);
}

template <typename T>
constexpr Point3<T> operator+(const Point3<T>& lhs, const Point3<T>& rhs)
{
    return Point3<T>(lhs) += rhs;
}

template <typename T>
constexpr Point3<T> operator+(const Point3<T>& lhs, const Vec3<T>& rhs)
{
    return Point3<T>(lhs) += rhs;
}

template <typename T>
constexpr Point3<T> operator+(const Vec3<T>& lhs, const Point3<T>& rhs)
{
    return Point3<T>(rhs) += lhs;
}

template <typename T>
constexpr Point3<T> operator-(const Point3<T>& lhs, const Vec3<T>& rhs)
{
    return Point3<T>(lhs) -= rhs;
}

template <typename T>
constexpr Vec3<T> operator-(const Point3<T>& lhs, const Point3<T>& rhs)
{
    T x = lhs.x - rhs.x;
    T y = lhs.y - rhs.y;
    T z = lhs.z - rhs.z;
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr Point3<T> operator*(const Point3<T>& lhs, const T& rhs)
{
    return Point3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Point3<T> operator*(const T& lhs, const Point3<T>& rhs)
{
    return Point3<T>(rhs) *= lhs;
}

template <typename T>
constexpr Point3<T> operator-(const Point3<T>& v)
{
    return Point3<T>(-v.x, -v.y, -v.z);
}

template <typename T>
constexpr Vec4<T> operator+(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return Vec4<T>(lhs) += rhs;
}

template <typename T>
constexpr Vec4<T> operator-(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return Vec4<T>(lhs) -= rhs;
}

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const T& rhs)
{
    return Vec4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec4<T> operator*(const T& lhs, const Vec4<T>& rhs)
{
    return Vec4<T>(rhs) *= lhs;
}

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return Vec4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec4<T> operator/(const Vec4<T>& lhs, const T& rhs)
{
    return Vec4<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec4<T> operator/(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return Vec4<T>(lhs) /= rhs;
}

template <typename T>
constexpr Vec4<T> operator-(const Vec4<T>& v)
{
    return Vec4<T>(-v.x, -v.y, -v.z, -v.w);
}

template <typename T>
constexpr Vec4<T> abs(const Vec4<T>& v)
{
    return Vec4<T>(abs(v.x), abs(v.y), abs(v.z), abs(v.w));
}

template <typename T>
constexpr Vec4<T> min(const Vec4<T>& a, const Vec4<T>& b)
{
    return Vec4<T>(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z), min(a.w, b.w));
}

template <typename T>
constexpr Vec4<T> max(const Vec4<T>& a, const Vec4<T>& b)
{
    return Vec4<T>(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z), max(a.w, b.w));
}

template <typename T>
constexpr T dot(const Vec4<T>& a, const Vec4<T>& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

template <typename T>
constexpr Affine3<T> operator-(const Affine3<T>& m)
{
    return Affine3<T>(-m.l, -m.t);
}

template <typename T>
constexpr Mat4<T> operator*(const Mat4<T>& lhs, const Mat4<T>& rhs)
{
    return Mat4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat4<T> operator*(const Mat4<T>& lhs, const Affine3<T>& rhs)
{
    return Mat4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat4<T> operator*(const Affine3<T>& lhs, const Mat4<T>& rhs)
{
    return Mat4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat4<T> operator*(const Mat4<T>& lhs, const T& rhs)
{
    return Mat4<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat4<T> operator*(const T& lhs, const Mat4<T>& rhs)
{
    return Mat4<T>(rhs) *= lhs;
}

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Vec3<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y + lhs.m[2].x * rhs.z;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y + lhs.m[2].y * rhs.z;
    T z = lhs.m[0].z * rhs.x + lhs.m[1].z * rhs.y + lhs.m[2].z * rhs.z;
    T w = lhs.m[0].w * rhs.x + lhs.m[1].w * rhs.y + lhs.m[2].w * rhs.z;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Point3<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y + lhs.m[2].x * rhs.z + lhs.m[3].x;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y + lhs.m[2].y * rhs.z + lhs.m[3].y;
    T z = lhs.m[0].z * rhs.x + lhs.m[1].z * rhs.y + lhs.m[2].z * rhs.z + lhs.m[3].z;
    T w = lhs.m[0].w * rhs.x + lhs.m[1].w * rhs.y + lhs.m[2].w * rhs.z + lhs.m[3].w;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Vec4<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y + lhs.m[2].x * rhs.z + lhs.m[3].x * rhs.w;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y + lhs.m[2].y * rhs.z + lhs.m[3].y * rhs.w;
    T z = lhs.m[0].z * rhs.x + lhs.m[1].z * rhs.y + lhs.m[2].z * rhs.z + lhs.m[3].z * rhs.w;
    T w = lhs.m[0].w * rhs.x + lhs.m[1].w * rhs.y + lhs.m[2].w * rhs.z + lhs.m[3].w * rhs.w;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Mat4<T>& rhs)
{
    T x = rhs.m[0].x * lhs.x + rhs.m[0].y * lhs.y + rhs.m[0].z * lhs.z + rhs.m[0].w * lhs.w;
    T y = rhs.m[1].x * lhs.x + rhs.m[1].y * lhs.y + rhs.m[1].z * lhs.z + rhs.m[1].w * lhs.w;
    T z = rhs.m[2].x * lhs.x + rhs.m[2].y * lhs.y + rhs.m[2].z * lhs.z + rhs.m[2].w * lhs.w;
    T w = rhs.m[3].x * lhs.x + rhs.m[3].y * lhs.y + rhs.m[3].z * lhs.z + rhs.m[3].w * lhs.w;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr Mat4<T> operator-(const Mat4<T>& m)
{
    return Mat4<T>(-m.m[0], -m.m[1], -m.m[2], -m.m[3]);
}

template <typename T>
template <typename U>
constexpr Vec3<T>::Vec3(const U& v)
    : x(T(v))
    , y(T(v))
    , z(T(v))
{
}

template <typename T>
template <typename U>
constexpr Vec3<T>::Vec3(const U& x_, const U& y_, const U& z_)
    : x(T(x_))
    , y(T(y_))
    , z(T(z_))
{
}

template <typename T>
template <typename U>
constexpr Vec3<T>::Vec3(const Vec3<U>& v)
    : x(T(v.x))
    , y(T(v.y))
    , z(T(v.z))
{
}

template <typename T>
constexpr T& Vec3<T>::operator[](size_t idx)
{
    QRE_ASSERT(idx < 3);
    return *(&x + idx);
}

template <typename T>
constexpr const T& Vec3<T>::operator[](size_t idx) const
{
    QRE_ASSERT(idx < 3);
    return *(&x + idx);
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator+=(const Vec3<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    return *this;
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator-=(const Vec3<T>& rhs)
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    return *this;
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator*=(const T& rhs)
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    return *this;
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator*=(const Vec3<T>& rhs)
{
    x *= rhs.x;
    y *= rhs.y;
    z *= rhs.z;
    return *this;
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator/=(const T& rhs)
{
    x /= rhs;
    y /= rhs;
    z /= rhs;
    return *this;
}

template <typename T>
constexpr Vec3<T>& Vec3<T>::operator/=(const Vec3<T>& rhs)
{
    x /= rhs.x;
    y /= rhs.y;
    z /= rhs.z;

    return *this;
}

template <typename T>
inline Vec3<T> Vec3<T>::Normalize() const
{
    return *this * rsqrt(LengthSq());
}

template <typename T>
inline Vec3<T> Vec3<T>::NormalizeSafe() const
{
    return select(*this == Vec3<T>(0), *this, Normalize());
}

template <typename T>
constexpr Vec2<T> Vec3<T>::xy() const
{
    return Vec2<T>(x, y);
}

template <typename T>
constexpr Vec3<T> Vec3<T>::XAxis()
{
    return Vec3<T>(1, 0, 0);
}

template <typename T>
constexpr Vec3<T> Vec3<T>::YAxis()
{
    return Vec3<T>(0, 1, 0);
}

template <typename T>
constexpr Vec3<T> Vec3<T>::ZAxis()
{
    return Vec3<T>(0, 0, 1);
}

template <typename T>
constexpr Vec3<T> Vec3<T>::Normal(const Vec3<T>& a, const Vec3<T>& b, const Vec3<T>& c)
{
    return cross(b - a, c - a);
}

template <typename T>
constexpr T Vec3<T>::LengthSq() const
{
    return dot(*this, *this);
}

template <typename T>
template <typename U>
constexpr Point3<T>::Point3(const U& x_, const U& y_, const U& z_)
    : x(T(x_))
    , y(T(y_))
    , z(T(z_))
{
}

template <typename T>
template <typename U>
constexpr Point3<T>::Point3(const U& v)
    : x(T(v))
    , y(T(v))
    , z(T(v))
{
}

template <typename T>
template <typename U>
constexpr Point3<T>::Point3(const Point3<U>& v)
    : x(T(v.x))
    , y(T(v.y))
    , z(T(v.z))
{
}

template <typename T>
constexpr Point3<T>& Point3<T>::operator+=(const Point3<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    return *this;
}

template <typename T>
constexpr Point3<T>& Point3<T>::operator+=(const Vec3<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    return *this;
}

template <typename T>
constexpr Point3<T>& Point3<T>::operator-=(const Vec3<T> & rhs)
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    return *this;
}

template <typename T>
constexpr Point3<T>& Point3<T>::operator*=(const T& rhs)
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    return *this;
}

template <typename T>
constexpr Point3<T> Point3<T>::Origin()
{
    return Point3<T>(0, 0, 0);
}

template <typename T>
constexpr T Point3<T>::DistSq(const Point3<T>& a, const Point3<T>& b)
{
    return (a - b).LengthSq();
}

template <typename T>
constexpr Vec3<T> Point3<T>::Normal(const Point3<T>& p0, const Point3<T>& p1, const Point3<T>& p2)
{
    return cross(p1 - p0, p2 - p0);
}

template <typename T>
template <typename U>
constexpr Vec4<T>::Vec4(const U& v)
    : x(T(v))
    , y(T(v))
    , z(T(v))
    , w(T(v))
{
}

template <typename T>
template <typename U>
constexpr Vec4<T>::Vec4(const U& x_, const U& y_, const U& z_, const U& w_)
    : x(T(x_))
    , y(T(y_))
    , z(T(z_))
    , w(T(w_))
{
}

template <typename T>
template <typename U>
constexpr Vec4<T>::Vec4(const Vec4<U>& v)
    : x(T(v.x))
    , y(T(v.y))
    , z(T(v.z))
    , w(T(v.w))
{
}

template <typename T>
constexpr Vec4<T>::Vec4(const Vec2<T>& xyz)
    : x(xyz.x)
    , y(xyz.y)
    , z(T(0))
    , w(T(0))
{
}

template <typename T>
constexpr Vec4<T>::Vec4(const Vec3<T>& xyz)
    : x(xyz.x)
    , y(xyz.y)
    , z(xyz.z)
    , w(T(0))
{
}

template <typename T>
constexpr Vec4<T>::Vec4(const Point3<T>& xyz)
    : x(xyz.x)
    , y(xyz.y)
    , z(xyz.z)
    , w(T(1))
{
}

template <typename T>
constexpr T& Vec4<T>::operator[](size_t idx)
{
    QRE_ASSERT(idx < 4);  
    return *(&x + idx);
}

template <typename T>
constexpr const T& Vec4<T>::operator[](size_t idx) const
{
    QRE_ASSERT(idx < 4);  
    return *(&x + idx);
}

template <typename T>
constexpr Vec4<T>& Vec4<T>::operator+=(const Vec4<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    w += rhs.w;
    return *this;
}

template <typename T>
constexpr Vec4<T>& Vec4<T>::operator-=(const Vec4<T>& rhs)
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    w -= rhs.w;
    return *this;
}

template <typename T>
constexpr Vec4<T>& Vec4<T>::operator*=(const T& rhs)
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    w *= rhs;
    return *this;
}


template <typename T>
constexpr Vec4<T>& Vec4<T>::operator*=(const Vec4<T>& rhs)
{
    x *= rhs.x;
    y *= rhs.y;
    z *= rhs.z;
    w *= rhs.w;
    return *this;
}

template <typename T>
constexpr Vec4<T>& Vec4<T>::operator/=(const Vec4<T>& rhs)
{
    x /= rhs.x;
    y /= rhs.y;
    z /= rhs.z;
    w /= rhs.w;
    return *this;
}

template <typename T>
constexpr Vec4<T>& Vec4<T>::operator/=(const T& rhs)
{
    x /= rhs;
    y /= rhs;
    z /= rhs;
    w /= rhs;
    return *this;
}

template <typename T>
constexpr auto operator==(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z && lhs.w == rhs.w;
}

template <typename T>
constexpr auto operator!=(const Vec4<T>& lhs, const Vec4<T>& rhs)
{
    return lhs.x != rhs.x || lhs.y != rhs.y || lhs.z != rhs.z || lhs.w != rhs.w;
}

template <typename T>
inline Vec4<T> Vec4<T>::Normalize() const
{
    return *this * rsqrt(LengthSq());
}

template <typename T>
inline Vec4<T> Vec4<T>::NormalizeSafe() const
{
    return select(*this == Vec4<T>(0), *this, Normalize());
}

template <typename T>
inline Vec4<T> Vec4<T>::NormalizePlane() const
{
    return *this * rsqrt(xyz().LengthSq());
}

template <typename T>
inline Vec4<T> Vec4<T>::NormalizePlaneSafe() const
{
    return select(xyz() == Vec3<T>(0), Vec4<T>(0), NormalizePlane());
}

template <typename T>
constexpr Vec2<T> Vec4<T>::xy() const
{
    return Vec2<T>(x, y);
}

template <typename T>
constexpr Vec3<T> Vec4<T>::xyz() const
{
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr Vec4<T> Vec4<T>::Euclidean() const
{
    return select(w == T(0), *this, Vec4<T>(x / w, y / w, z / w, T(1)));
}

template <typename T>
constexpr Vec4<T> Vec4<T>::XAxis()
{
    return Vec4<T>(1, 0, 0, 0);
}

template <typename T>
constexpr Vec4<T> Vec4<T>::YAxis()
{
    return Vec4<T>(0, 1, 0, 0);
}

template <typename T>
constexpr Vec4<T> Vec4<T>::ZAxis()
{
    return Vec4<T>(0, 0, 1, 0);
}

template <typename T>
constexpr Vec4<T> Vec4<T>::WAxis()
{
    return Vec4<T>(0, 0, 0, 1);
}

template <typename T>
constexpr Vec4<T> Vec4<T>::Plane(const Point3<T>& point, const Vec3<T>& normal)
{
    return Vec4<T>(normal, dot(point - Point3<T>::Origin(), normal));
}

template <typename T>
constexpr Vec4<T> Vec4<T>::Plane(const Point3<T>& p0, const Point3<T>& p1, const Point3<T>& p2)
{
    return Plane(p0, Point3<T>::Normal(p0, p1, p2));
}

template <typename T>
constexpr T Vec4<T>::LengthSq() const
{
    return dot(*this, *this);
}

template <typename T>
constexpr Mat2<T> operator*(const Mat2<T>& lhs, const T& rhs)
{
    return Mat2<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat2<T> operator*(const T& lhs, const Mat2<T>& rhs)
{
    return Mat2<T>(rhs) *= lhs;
}

template <typename T>
constexpr Mat2<T> operator*(const Mat2<T>& lhs, const Mat2<T>& rhs)
{
    return Mat2<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec2<T> operator*(const Mat2<T>& lhs, const Vec2<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[1].x * rhs.y;
    T y = lhs.m[0].y * rhs.x + lhs.m[1].y * rhs.y;
    return Vec2<T>(x, y);
}

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const Mat2<T>& rhs)
{
    T x = lhs.m[0].x * rhs.x + lhs.m[0].y * rhs.y;
    T y = lhs.m[1].x * rhs.x + lhs.m[1].y * rhs.y;
    return Vec2<T>(x, y);
}

template <typename T>
constexpr Mat2<T>::Mat2(const Vec2<T>& v0, const Vec2<T>& v1)
    : m{ v0, v1 }
{
}

template <typename T>
constexpr Mat2<T>& Mat2<T>::operator*=(const T& rhs)
{
    m[0] *= rhs;
    m[1] *= rhs;
    return *this;
}

template <typename T>
constexpr Mat2<T>& Mat2<T>::operator/=(const T& rhs)
{
    m[0] /= rhs;
    m[1] /= rhs;
    return *this;
}

template <typename T>
constexpr Mat2<T>& Mat2<T>::operator*=(const Mat2<T>& rhs)
{
    Mat2<T> r;

    r.m[0].x = m[0].x * rhs.m[0].x + m[1].x * rhs.m[0].y;
    r.m[0].y = m[0].y * rhs.m[0].x + m[1].y * rhs.m[0].y;

    r.m[1].x = m[0].x * rhs.m[1].x + m[1].x * rhs.m[1].y;
    r.m[1].y = m[0].y * rhs.m[1].x + m[1].y * rhs.m[1].y;

    return (*this = r);
}

template <typename T>
constexpr Mat2<T> operator-(const Mat2<T>& m)
{
    return Mat2<T>(-m.m[0], -m.m[1]);
}

template <typename T>
constexpr T Mat2<T>::Determinant() const
{
    return cross(m[0], m[1]);
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Transpose() const
{
    Mat2<T> r;

    r.m[0].x = m[0].x;
    r.m[0].y = m[1].x;

    r.m[1].x = m[0].y;
    r.m[1].y = m[1].y;

    return r;
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Cofactor() const
{
    Mat2<T> r;

    r.m[0].x =  m[1].y;
    r.m[0].y = -m[0].y;

    r.m[1].x = -m[1].x;
    r.m[1].y =  m[0].x;

    return r;
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Inverse() const
{
    T det = Determinant();
    return (T(1) / det) * Cofactor().Transpose();
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Identity()
{
    return Mat2<T>(Vec2<T>::XAxis(), Vec2<T>::YAxis());
}

template <typename T>
inline Mat2<T> Mat2<T>::Rotation(const T& angle)
{
    T c = cos(angle);
    T s = sin(angle);
    Mat2<T> r;

    r.m[0].x = c;
    r.m[0].y = s;

    r.m[1].x = -s;
    r.m[1].y = c;

    return r;
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Scale(const T& scaleX, const T& scaleY)
{
    Mat2<T> r;

    r.m[0].x = scaleX;
    r.m[0].y = T(0);

    r.m[1].x = T(0);
    r.m[1].y = scaleY;

    return r;
}

template <typename T>
constexpr Mat2<T> Mat2<T>::Scale(const Vec2<T>& scale)
{
    return Scale(scale.x, scale.y);
}

// Equivalent to Mat2<T>::Rotation(axis, angle) * Mat2<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Mat2<T> Mat2<T>::ScaleRotation(const Vec2<T>& scale, const T& angle)
{
    Mat2<T> r = Rotation(angle);
    r.m[0] *= scale.x;
    r.m[1] *= scale.y;
    return r;
}

template <typename T>
constexpr Mat2<T> abs(const Mat2<T>& v)
{
    return Mat2<T>(abs(v.m[0]), abs(v.m[1]));
}

template <typename T>
constexpr Mat2<T> min(const Mat2<T>& a, const Mat2<T>& b)
{
    return Mat2<T>(min(a.m[0], b.m[0]), min(a.m[1], b.m[1]));
}

template <typename T>
constexpr Mat2<T> max(const Mat2<T>& a, const Mat2<T>& b)
{
    return Mat2<T>(max(a.m[0], b.m[0]), max(a.m[1], b.m[1]));
}

template <typename T>
constexpr auto operator==(const Mat2<T>& lhs, const Mat2<T>& rhs)
{
    return lhs.m[0] == rhs.m[0] && lhs.m[1] == rhs.m[1];
}

template <typename T>
constexpr auto operator!=(const Mat2<T>& lhs, const Mat2<T>& rhs)
{
    return lhs.m[0] != rhs.m[0] || lhs.m[1] != rhs.m[1];
}


template <typename T>
constexpr Mat3<T>::Mat3(const Vec3<T>& v0, const Vec3<T>& v1, const Vec3<T>& v2)
    : m { v0, v1, v2 }
{
}

template <typename T>
constexpr Mat3<T>& Mat3<T>::operator*=(const T& rhs)
{
    m[0] *= rhs;
    m[1] *= rhs;
    m[2] *= rhs;
    return *this;
}

template <typename T>
constexpr Mat3<T> operator*(const Mat3<T>& lhs, const Mat3<T>& rhs)
{
    return Mat3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Mat3<T>& Mat3<T>::operator/=(const T& rhs)
{
    m[0] /= rhs;
    m[1] /= rhs;
    m[2] /= rhs;
    return *this;
}

template <typename T>
constexpr Mat3<T>& Mat3<T>::operator*=(const Mat3<T>& rhs)
{
    Mat3<T> r;

    r.m[0].x = m[0].x * rhs.m[0].x + m[1].x * rhs.m[0].y + m[2].x * rhs.m[0].z;
    r.m[0].y = m[0].y * rhs.m[0].x + m[1].y * rhs.m[0].y + m[2].y * rhs.m[0].z;
    r.m[0].z = m[0].z * rhs.m[0].x + m[1].z * rhs.m[0].y + m[2].z * rhs.m[0].z;

    r.m[1].x = m[0].x * rhs.m[1].x + m[1].x * rhs.m[1].y + m[2].x * rhs.m[1].z;
    r.m[1].y = m[0].y * rhs.m[1].x + m[1].y * rhs.m[1].y + m[2].y * rhs.m[1].z;
    r.m[1].z = m[0].z * rhs.m[1].x + m[1].z * rhs.m[1].y + m[2].z * rhs.m[1].z;

    r.m[2].x = m[0].x * rhs.m[2].x + m[1].x * rhs.m[2].y + m[2].x * rhs.m[2].z;
    r.m[2].y = m[0].y * rhs.m[2].x + m[1].y * rhs.m[2].y + m[2].y * rhs.m[2].z;
    r.m[2].z = m[0].z * rhs.m[2].x + m[1].z * rhs.m[2].y + m[2].z * rhs.m[2].z;

    return (*this = r);
}

template <typename T>
constexpr T Mat3<T>::Determinant() const
{
    return dot(m[0], cross(m[1], m[2]));
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Transpose() const
{
    Mat3<T> r;

    r.m[0].x = m[0].x;
    r.m[0].y = m[1].x;
    r.m[0].z = m[2].x;

    r.m[1].x = m[0].y;
    r.m[1].y = m[1].y;
    r.m[1].z = m[2].y;

    r.m[2].x = m[0].z;
    r.m[2].y = m[1].z;
    r.m[2].z = m[2].z;

    return r;
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Cofactor() const
{
    return Mat3<T>(cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1]));
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Inverse() const
{
    T det = Determinant();
    return (T(1) / det) * Cofactor().Transpose();
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Identity()
{
    return Mat3<T>(Vec3<T>::XAxis(), Vec3<T>::YAxis(), Vec3<T>::ZAxis());
}

template <typename T>
inline Mat3<T> Mat3<T>::Rotation(const Vec3<T>& axis, const T& angle)
{
    T x = axis.x;
    T y = axis.y;
    T z = axis.z;
    T c = cos(angle);
    T s = sin(angle);
    T d = T(1) - c;
    Mat3<T> r;

    r.m[0].x = d * x * x + c;
    r.m[0].y = d * x * y + z * s;
    r.m[0].z = d * x * z - y * s;

    r.m[1].x = d * x * y - z * s;
    r.m[1].y = d * y * y + c;
    r.m[1].z = d * y * z + x * s;

    r.m[2].x = d * x * z + y * s;
    r.m[2].y = d * y * z - x * s;
    r.m[2].z = d * z * z + c;

    return r;
}

template <typename T>
inline Mat3<T> Mat3<T>::Rotation(const Quat<T>& q)
{
    T l = dot(q, q);
    T s = T(2) / l;
    T x = q.x;
    T y = q.y;
    T z = q.z;
    T w = q.w;
    Mat3<T> r;

    T xx = s * x * x;
    T xy = s * x * y;
    T xz = s * x * z;
    T xw = s * w * x;
    T yy = s * y * y;
    T yz = s * y * z;
    T yw = s * w * y;
    T zz = s * z * z;
    T zw = s * w * z;

    r.m[0].x = T(1) - (yy + zz);
    r.m[0].y = xy + zw;
    r.m[0].z = xz - yw;

    r.m[1].x = xy - zw;
    r.m[1].y = T(1) - (zz + xx);
    r.m[1].z = yz + xw;

    r.m[2].x = xz + yw;
    r.m[2].y = yz - xw;
    r.m[2].z = T(1) - (xx + yy);

    return r;
}

template <typename T>
inline Mat3<T> Mat3<T>::Rotation(const Vec3<T>& from, const Vec3<T>& to)
{
    Vec3<T> axis = cross(from, to);
    T x = axis.x;
    T y = axis.y;
    T z = axis.z;
    T c = dot(from, to);
    T d = T(1) / (T(1) + c);
    Mat3<T> r;

    r.m[0].x = d * x * x + c;
    r.m[0].y = d * x * y + z;
    r.m[0].z = d * x * z - y;

    r.m[1].x = d * x * y - z;
    r.m[1].y = d * y * y + c;
    r.m[1].z = d * y * z + x;

    r.m[2].x = d * x * z + y;
    r.m[2].y = d * y * z - x;
    r.m[2].z = d * z * z + c;

    return r;
}

template <typename T>
inline Mat3<T> Mat3<T>::RotationX(const T& angle)
{
    T c = cos(angle);
    T s = sin(angle);
    Mat3<T> r;

    r.m[0].x = T(1);
    r.m[0].y = T(0);
    r.m[0].z = T(0);

    r.m[1].x = T(0);
    r.m[1].y = c;
    r.m[1].z = s;

    r.m[2].x = T(0);
    r.m[2].y = -s;
    r.m[2].z = c;

    return r;
}

template <typename T>
inline Mat3<T> Mat3<T>::RotationY(const T& angle)
{
    T c = cos(angle);
    T s = sin(angle);
    Mat3<T> r;

    r.m[0].x = c;
    r.m[0].y = T(0);
    r.m[0].z = -s;

    r.m[1].x = T(0);
    r.m[1].y = T(1);
    r.m[1].z = T(0);

    r.m[2].x = s;
    r.m[2].y = T(0);
    r.m[2].z = c;

    return r;
}

template <typename T>
inline Mat3<T> Mat3<T>::RotationZ(const T& angle)
{
    T c = cos(angle);
    T s = sin(angle);
    Mat3<T> r;

    r.m[0].x = c;
    r.m[0].y = s;
    r.m[0].z = T(0);

    r.m[1].x = -s;
    r.m[1].y = c;
    r.m[1].z = T(0);

    r.m[2].x = T(0);
    r.m[2].y = T(0);
    r.m[2].z = T(1);

    return r;
}

// Equivalent to Mat3<T>::RotationX(angleX) * Mat3<T>::RotationY(angleY) * Mat3<T>::RotationZ(angleZ)
template <typename T>
inline Mat3<T> Mat3<T>::RotationZYX(const T& angleX, const T& angleY, const T& angleZ)
{
    T cx = cos(angleX);
    T cy = cos(angleY);
    T cz = cos(angleZ);
    T sx = sin(angleX);
    T sy = sin(angleY);
    T sz = sin(angleZ);
    Mat3<T> r;

    r.m[0].x = cy * cz;
    r.m[0].y = cx * sz + cz * sx * sy;
    r.m[0].z = sx * sz - cx * cz * sy;

    r.m[1].x = -cy * sz;
    r.m[1].y = cx * cz - sx * sy * sz;
    r.m[1].z = cz * sx + cx * sy * sz;

    r.m[2].x = sy;
    r.m[2].y = -cy * sx;
    r.m[2].z = cx * cy;

    return r;
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Scale(const T& scaleX, const T& scaleY, const T& scaleZ)
{
    Mat3<T> r;

    r.m[0].x = scaleX;
    r.m[0].y = T(0);
    r.m[0].z = T(0);

    r.m[1].x = T(0);
    r.m[1].y = scaleY;
    r.m[1].z = T(0);

    r.m[2].x = T(0);
    r.m[2].y = T(0);
    r.m[2].z = scaleZ;

    return r;
}

template <typename T>
constexpr Mat3<T> Mat3<T>::Scale(const Vec3<T>& scale)
{
    return Scale(scale.x, scale.y, scale.z);
}

// Equivalent to Mat3<T>::Rotation(axis, angle) * Mat3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Mat3<T> Mat3<T>::ScaleRotation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle)
{
    Mat3<T> r = Rotation(axis, angle);
    r.m[0] *= scale.x;
    r.m[1] *= scale.y;
    r.m[2] *= scale.z;
    return r;
}

// Equivalent to Mat3<T>::Rotation(q) * Mat3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Mat3<T> Mat3<T>::ScaleRotation(const Vec3<T>& scale, const Quat<T>& q)
{
    Mat3<T> r = Rotation(q);
    r.m[0] *= scale.x;
    r.m[1] *= scale.y;
    r.m[2] *= scale.z;
    return r;
}

template <typename T>
constexpr Mat3<T> operator-(const Mat3<T>& m)
{
    return Mat3<T>(-m.m[0], -m.m[1], -m.m[2]);
}

template <typename T>
constexpr Mat3<T> abs(const Mat3<T>& v)
{
    return Mat3<T>(abs(v.m[0]), abs(v.m[1]), abs(v.m[2]));
}

template <typename T>
constexpr Mat3<T> min(const Mat3<T>& a, const Mat3<T>& b)
{
    return Mat3<T>(min(a.m[0], b.m[0]), min(a.m[1], b.m[1]), min(a.m[2], b.m[2]));
}

template <typename T>
constexpr Mat3<T> max(const Mat3<T>& a, const Mat3<T>& b)
{
    return Mat3<T>(max(a.m[0], b.m[0]), max(a.m[1], b.m[1]), max(a.m[2], b.m[2]));
}

template <typename T>
constexpr auto operator==(const Mat3<T>& lhs, const Mat3<T>& rhs)
{
    return lhs.m[0] == rhs.m[0] && lhs.m[1] == rhs.m[1] && lhs.m[2] == rhs.m[2];
}

template <typename T>
constexpr auto operator!=(const Mat3<T>& lhs, const Mat3<T>& rhs)
{
    return lhs.m[0] != rhs.m[0] || lhs.m[1] != rhs.m[1] || lhs.m[2] != rhs.m[2];
}

template <typename T>
constexpr Affine3<T>::Affine3(const Vec3<T>& v0, const Vec3<T>& v1, const Vec3<T>& v2, const Point3<T> &v3)
    : l(v0, v1, v2)
    , t(v3)
{
}

template <typename T>
constexpr Affine3<T>::Affine3(const Mat3<T>& basis, const Point3<T>& origin)
    : l(basis)
    , t(origin)
{
}

template <typename T>
Affine3<T>& Affine3<T>::operator*=(const Affine3<T>& rhs)
{
    t += l * rhs.t;
    l *= rhs.l;

    return *this;
}

template <typename T>
constexpr auto operator==(const Affine3<T>& lhs, const Affine3<T>& rhs)
{
    return lhs.l == rhs.l && lhs.t == rhs.t;
}

template <typename T>
constexpr auto operator!=(const Affine3<T>& lhs, const Affine3<T>& rhs)
{
    return lhs.l != rhs.l || lhs.t != rhs.t;
}

template <typename T>
constexpr Affine3<T> operator*(const Affine3<T>& lhs, const Affine3<T>& rhs)
{
    return Affine3<T>(lhs) *= rhs;
}

template <typename T>
constexpr Vec3<T> operator*(const Affine3<T>& lhs, const Vec3<T>& rhs)
{
    T x = lhs.l.m[0].x * rhs.x + lhs.l.m[1].x * rhs.y + lhs.l.m[2].x * rhs.z;
    T y = lhs.l.m[0].y * rhs.x + lhs.l.m[1].y * rhs.y + lhs.l.m[2].y * rhs.z;
    T z = lhs.l.m[0].z * rhs.x + lhs.l.m[1].z * rhs.y + lhs.l.m[2].z * rhs.z;
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr Point3<T> operator*(const Affine3<T>& lhs, const Point3<T>& rhs)
{
    T x = lhs.l.m[0].x * rhs.x + lhs.l.m[1].x * rhs.y + lhs.l.m[2].x * rhs.z + lhs.t.x;
    T y = lhs.l.m[0].y * rhs.x + lhs.l.m[1].y * rhs.y + lhs.l.m[2].y * rhs.z + lhs.t.y;
    T z = lhs.l.m[0].z * rhs.x + lhs.l.m[1].z * rhs.y + lhs.l.m[2].z * rhs.z + lhs.t.z;
    return Point3<T>(x, y, z);
}

template <typename T>
constexpr Vec4<T> operator*(const Affine3<T>& lhs, const Vec4<T>& rhs)
{
    T x = lhs.l.m[0].x * rhs.x + lhs.l.m[1].x * rhs.y + lhs.l.m[2].x * rhs.z + lhs.t.x * rhs.w;
    T y = lhs.l.m[0].y * rhs.x + lhs.l.m[1].y * rhs.y + lhs.l.m[2].y * rhs.z + lhs.t.y * rhs.w;
    T z = lhs.l.m[0].z * rhs.x + lhs.l.m[1].z * rhs.y + lhs.l.m[2].z * rhs.z + lhs.t.z * rhs.w;
    T w = rhs.w;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Affine3<T>& rhs)
{
    T x = rhs.l.m[0].x * lhs.x + rhs.l.m[0].y * lhs.y + rhs.l.m[0].z * lhs.z;
    T y = rhs.l.m[1].x * lhs.x + rhs.l.m[1].y * lhs.y + rhs.l.m[1].z * lhs.z;
    T z = rhs.l.m[2].x * lhs.x + rhs.l.m[2].y * lhs.y + rhs.l.m[2].z * lhs.z;
    T w = rhs.t.x * lhs.x + rhs.t.y * lhs.y + rhs.t.z * lhs.z + lhs.w;
    return Vec4<T>(x, y, z, w);
}

template <typename T>
constexpr T Affine3<T>::Determinant() const
{
    return l.Determinant();
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Cofactor() const
{
    return Affine3<T>(l.Cofactor());
}

template <typename T>
constexpr Affine3<T> Affine3<T>::RigidInverse() const
{
    Mat3<T> b = l.Transpose();
    return Affine3<T>(b, b * -t);
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Inverse() const
{
    Mat3<T> b = l.Inverse();
    return Affine3<T>(b, b * -t);
}

template <typename T>
constexpr void Affine3<T>::StoreTransposed(T* dst) const
{
    Affine3<T> tmp = *this;

    dst[ 0] = tmp.l.m[0].x;
    dst[ 1] = tmp.l.m[1].x;
    dst[ 2] = tmp.l.m[2].x;
    dst[ 3] = tmp.t.x;

    dst[ 4] = tmp.l.m[0].y;
    dst[ 5] = tmp.l.m[1].y;
    dst[ 6] = tmp.l.m[2].y;
    dst[ 7] = tmp.t.y;

    dst[ 8] = tmp.l.m[0].z;
    dst[ 9] = tmp.l.m[1].z;
    dst[10] = tmp.l.m[2].z;
    dst[11] = tmp.t.z;
}


template <typename T>
constexpr void Affine3<T>::ExtractScaleRotationTranslation(Vec3<T>* scale, Quat<T>* q, Point3<T>* tr) const
{
    scale->x = sqrt(l.m[0].LengthSq());
    scale->y = sqrt(l.m[1].LengthSq());
    scale->z = sqrt(l.m[2].LengthSq());

    Mat3<T> rotationMatrix = this->l;

    // Remove the scale
    rotationMatrix.m[0] /= scale->x;
    rotationMatrix.m[1] /= scale->y;
    rotationMatrix.m[2] /= scale->z;

    T trace = rotationMatrix.m[0].x + rotationMatrix.m[1].y + rotationMatrix.m[2].z;
    if (trace > T(0))
    {
        T root = sqrt(trace + T(1));
        q->w = T(0.5) * root;
        root = T(0.5) / root;
        q->x = root * (rotationMatrix.m[1].z -  rotationMatrix.m[2].y);
        q->y = root * (rotationMatrix.m[2].x -  rotationMatrix.m[0].z);
        q->z = root * (rotationMatrix.m[0].y -  rotationMatrix.m[1].x);
    } 
    else
    {
        // Set i to the index of the row with the largest value on the diagonal
        size_t i = 0;
        if(rotationMatrix.m[1].y > rotationMatrix.m[0].x) 
        {
            i = 1;
        }

        if(rotationMatrix.m[2].z > rotationMatrix.m[i][i]) 
        {
            i = 2;
        }

        // Equivalent to 
        // size_t j = (i + 1) % 3;
        // size_t k = (j + 1) % 3;
        size_t j = (0x9 >> (i << 1)) & 0x3;
        size_t k = (0x12 >> (i << 1)) & 0x3;

        T root = sqrt(rotationMatrix.m[i][i] -  rotationMatrix.m[j][j] -  rotationMatrix.m[k][k] + T(1));

        (*q)[i] = T(0.5) * root;
        root = T(0.5) / root;
        (*q)[j] = root * (rotationMatrix.m[i][j] + rotationMatrix.m[j][i]);
        (*q)[k] = root * (rotationMatrix.m[i][k] + rotationMatrix.m[k][i]);
        q->w = root * (rotationMatrix.m[j][k] - rotationMatrix.m[k][j]);
    } 

    *tr = t;
}

template <typename T>
constexpr Affine3<T> Affine3<T>::LoadTransposed(const T* src)
{
    Affine3<T> result;

    result.l.m[0].x = src[0];
    result.l.m[1].x = src[1];
    result.l.m[2].x = src[2];
    result.t.x = src[3];

    result.l.m[0].y = src[4];
    result.l.m[1].y = src[5];
    result.l.m[2].y = src[6];
    result.t.y = src[7];

    result.l.m[0].z = src[8];
    result.l.m[1].z = src[9];
    result.l.m[2].z = src[10];
    result.t.z = src[11];

    return result;
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Identity()
{
    return Affine3<T>(Mat3<T>::Identity(), Point3<T>::Origin());
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Translation(const T& x, const T& y, const T& z)
{
    return Affine3<T>(Mat3<T>::Identity(), Point3<T>(x, y, z));
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Translation(const Vec3<T>& tr)
{
    return Affine3<T>(Mat3<T>::Identity(), Point3<T>(tr.x, tr.y, tr.z));
}

template <typename T>
inline Affine3<T> Affine3<T>::Rotation(const Vec3<T>& axis, const T& angle)
{
    return Affine3(Mat3<T>::Rotation(axis, angle), Point3<T>::Origin());
}

template <typename T>
inline Affine3<T> Affine3<T>::Rotation(const Vec3<T>& from, const Vec3<T>& to)
{
    return Affine3(Mat3<T>::Rotation(from, to), Point3<T>::Origin());
}

template <typename T>
inline Affine3<T> Affine3<T>::Rotation(const Quat<T>& q)
{
    return Affine3(Mat3<T>::Rotation(q), Point3<T>::Origin());
}

template <typename T>
inline Affine3<T> Affine3<T>::RotationX(const T& angle)
{
    return Affine3(Mat3<T>::RotationX(angle), Point3<T>::Origin());
}

template <typename T>
inline Affine3<T> Affine3<T>::RotationY(const T& angle)
{
    return Affine3(Mat3<T>::RotationY(angle), Point3<T>::Origin());
}

template <typename T>
inline Affine3<T> Affine3<T>::RotationZ(const T& angle)
{
    return Affine3(Mat3<T>::RotationZ(angle), Point3<T>::Origin());
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Scale(const T& scaleX, const T& scaleY, const T& scaleZ)
{
    return Affine3(Mat3<T>::Scale(scaleX, scaleY, scaleZ), Point3<T>::Origin());
}

template <typename T>
constexpr Affine3<T> Affine3<T>::Scale(const Vec3<T>& scale)
{
    return Affine3(Mat3<T>::Scale(scale), Point3<T>::Origin());
}

// Equivalent to Affine3<T>::Rotation(axis, angle) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Affine3<T> Affine3<T>::ScaleRotation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle)
{
    return Affine3(Mat3<T>::ScaleRotation(scale, axis, angle), Point3<T>::Origin());
}

// Equivalent to Affine3<T>::Rotation(q) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Affine3<T> Affine3<T>::ScaleRotation(const Vec3<T>& scale, const Quat<T>& q)
{
    return Affine3(Mat3<T>::ScaleRotation(scale, q), Point3<T>::Origin());
}

// Equivalent to Affine3<T>::Translation(tr) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
constexpr Affine3<T> Affine3<T>::ScaleTranslation(const Vec3<T>& scale, const Vec3<T>& tr)
{
    return Affine3(Mat3<T>::Scale(scale), Point3<T>(tr.x, tr.y, tr.z));
}

// Equivalent to Affine3<T>::Translation(tr) * Affine3<T>::Rotation(axis, angle) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Affine3<T> Affine3<T>::ScaleRotationTranslation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle, const Vec3<T>& tr)
{
    return Affine3(Mat3<T>::ScaleRotation(scale, axis, angle), Point3<T>(tr.x, tr.y, tr.z));
}

// Equivalent to Affine3<T>::Translation(tr) * Affine3<T>::Rotation(q) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Affine3<T> Affine3<T>::ScaleRotationTranslation(const Vec3<T>& scale, const Quat<T>& q, const Vec3<T>& tr)
{
    return Affine3(Mat3<T>::ScaleRotation(scale, q), Point3<T>(tr.x, tr.y, tr.z));
}

// Equivalent to Affine3<T>::Translation(tr) * Affine3<T>::Rotation(q) * Affine3<T>::Scale(scale.x, scale.y, scale.z)
template <typename T>
inline Affine3<T> Affine3<T>::ScaleRotationTranslation(const Vec3<T>& scale, const Quat<T>& q, const Point3<T>& tr)
{
    return Affine3(Mat3<T>::ScaleRotation(scale, q), tr);
}

template <typename T>
constexpr Affine3<T> abs(const Affine3<T>& v)
{
    return Affine3<T>(abs(v.l), abs(v.t));
}

template <typename T>
constexpr Mat4<T>::Mat4(const Vec4<T>& v0, const Vec4<T>& v1, const Vec4<T>& v2, const Vec4<T> &v3)
    : m { v0, v1, v2, v3 }
{
}

template <typename T>
constexpr Mat4<T>::Mat4(const Mat3<T>& m_)
    : m { Vec4<T>(m_.m[0]), Vec4<T>(m_.m[1]), Vec4<T>(m_.m[2]), Vec4<T>(0, 0, 0, 1) }
{
}

template <typename T>
constexpr Mat4<T>::Mat4(const Affine3<T>& m_)
    : m { Vec4<T>(m_.l.m[0]), Vec4<T>(m_.l.m[1]), Vec4<T>(m_.l.m[2]), Vec4<T>(m_.t) }
{
}

template <typename T>
constexpr Mat4<T>& Mat4<T>::operator*=(const T& rhs)
{
    m[0] *= rhs;
    m[1] *= rhs;
    m[2] *= rhs;
    m[3] *= rhs;
    return *this;
}

template <typename T>
constexpr Mat4<T>& Mat4<T>::operator/=(const T& rhs)
{
    m[0] /= rhs;
    m[1] /= rhs;
    m[2] /= rhs;
    m[3] /= rhs;
    return *this;
}

template <typename T>
constexpr Mat4<T>& Mat4<T>::operator*=(const Mat4<T>& rhs)
{
    Mat4<T> r;

    r.m[0].x = m[0].x * rhs.m[0].x + m[1].x * rhs.m[0].y + m[2].x * rhs.m[0].z + m[3].x * rhs.m[0].w;
    r.m[0].y = m[0].y * rhs.m[0].x + m[1].y * rhs.m[0].y + m[2].y * rhs.m[0].z + m[3].y * rhs.m[0].w;
    r.m[0].z = m[0].z * rhs.m[0].x + m[1].z * rhs.m[0].y + m[2].z * rhs.m[0].z + m[3].z * rhs.m[0].w;
    r.m[0].w = m[0].w * rhs.m[0].x + m[1].w * rhs.m[0].y + m[2].w * rhs.m[0].z + m[3].w * rhs.m[0].w;

    r.m[1].x = m[0].x * rhs.m[1].x + m[1].x * rhs.m[1].y + m[2].x * rhs.m[1].z + m[3].x * rhs.m[1].w;
    r.m[1].y = m[0].y * rhs.m[1].x + m[1].y * rhs.m[1].y + m[2].y * rhs.m[1].z + m[3].y * rhs.m[1].w;
    r.m[1].z = m[0].z * rhs.m[1].x + m[1].z * rhs.m[1].y + m[2].z * rhs.m[1].z + m[3].z * rhs.m[1].w;
    r.m[1].w = m[0].w * rhs.m[1].x + m[1].w * rhs.m[1].y + m[2].w * rhs.m[1].z + m[3].w * rhs.m[1].w;

    r.m[2].x = m[0].x * rhs.m[2].x + m[1].x * rhs.m[2].y + m[2].x * rhs.m[2].z + m[3].x * rhs.m[2].w;
    r.m[2].y = m[0].y * rhs.m[2].x + m[1].y * rhs.m[2].y + m[2].y * rhs.m[2].z + m[3].y * rhs.m[2].w;
    r.m[2].z = m[0].z * rhs.m[2].x + m[1].z * rhs.m[2].y + m[2].z * rhs.m[2].z + m[3].z * rhs.m[2].w;
    r.m[2].w = m[0].w * rhs.m[2].x + m[1].w * rhs.m[2].y + m[2].w * rhs.m[2].z + m[3].w * rhs.m[2].w;

    r.m[3].x = m[0].x * rhs.m[3].x + m[1].x * rhs.m[3].y + m[2].x * rhs.m[3].z + m[3].x * rhs.m[3].w;
    r.m[3].y = m[0].y * rhs.m[3].x + m[1].y * rhs.m[3].y + m[2].y * rhs.m[3].z + m[3].y * rhs.m[3].w;
    r.m[3].z = m[0].z * rhs.m[3].x + m[1].z * rhs.m[3].y + m[2].z * rhs.m[3].z + m[3].z * rhs.m[3].w;
    r.m[3].w = m[0].w * rhs.m[3].x + m[1].w * rhs.m[3].y + m[2].w * rhs.m[3].z + m[3].w * rhs.m[3].w;

    return (*this = r);
}

template <typename T>
constexpr Mat4<T>& Mat4<T>::operator*=(const Affine3<T>& rhs)
{
    Mat4<T> r;

    r.m[0].x = m[0].x * rhs.l.m[0].x + m[1].x * rhs.l.m[0].y + m[2].x * rhs.l.m[0].z;
    r.m[0].y = m[0].y * rhs.l.m[0].x + m[1].y * rhs.l.m[0].y + m[2].y * rhs.l.m[0].z;
    r.m[0].z = m[0].z * rhs.l.m[0].x + m[1].z * rhs.l.m[0].y + m[2].z * rhs.l.m[0].z;
    r.m[0].w = m[0].w * rhs.l.m[0].x + m[1].w * rhs.l.m[0].y + m[2].w * rhs.l.m[0].z;

    r.m[1].x = m[0].x * rhs.l.m[1].x + m[1].x * rhs.l.m[1].y + m[2].x * rhs.l.m[1].z;
    r.m[1].y = m[0].y * rhs.l.m[1].x + m[1].y * rhs.l.m[1].y + m[2].y * rhs.l.m[1].z;
    r.m[1].z = m[0].z * rhs.l.m[1].x + m[1].z * rhs.l.m[1].y + m[2].z * rhs.l.m[1].z;
    r.m[1].w = m[0].w * rhs.l.m[1].x + m[1].w * rhs.l.m[1].y + m[2].w * rhs.l.m[1].z;

    r.m[2].x = m[0].x * rhs.l.m[2].x + m[1].x * rhs.l.m[2].y + m[2].x * rhs.l.m[2].z;
    r.m[2].y = m[0].y * rhs.l.m[2].x + m[1].y * rhs.l.m[2].y + m[2].y * rhs.l.m[2].z;
    r.m[2].z = m[0].z * rhs.l.m[2].x + m[1].z * rhs.l.m[2].y + m[2].z * rhs.l.m[2].z;
    r.m[2].w = m[0].w * rhs.l.m[2].x + m[1].w * rhs.l.m[2].y + m[2].w * rhs.l.m[2].z;

    r.m[3].x = m[0].x * rhs.t.x + m[1].x * rhs.t.y + m[2].x * rhs.t.z + m[3].x;
    r.m[3].y = m[0].y * rhs.t.x + m[1].y * rhs.t.y + m[2].y * rhs.t.z + m[3].y;
    r.m[3].z = m[0].z * rhs.t.x + m[1].z * rhs.t.y + m[2].z * rhs.t.z + m[3].z;
    r.m[3].w = m[0].w * rhs.t.x + m[1].w * rhs.t.y + m[2].w * rhs.t.z + m[3].w;

    return (*this = r);
}

template <typename T>
constexpr auto operator==(const Mat4<T>& lhs, const Mat4<T>& rhs)
{
    return lhs.m[0] == rhs.m[0] && lhs.m[1] == rhs.m[1] && lhs.m[2] == rhs.m[2] && rhs.m[3] == rhs.m[3];
}

template <typename T>
constexpr auto operator!=(const Mat4<T>& lhs, const Mat4<T>& rhs)
{
    return lhs.m[0] != rhs.m[0] || lhs.m[1] != rhs.m[1] || lhs.m[2] != rhs.m[2] || rhs.m[3] != rhs.m[3];
}

template <typename T>
constexpr T Mat4<T>::Determinant() const
{
    T x = +m[1].y * m[2].z * m[3].w - m[1].y * m[2].w * m[3].z -
           m[2].y * m[1].z * m[3].w + m[2].y * m[1].w * m[3].z +
           m[3].y * m[1].z * m[2].w - m[3].y * m[1].w * m[2].z;

    T y = -m[1].x * m[2].z * m[3].w + m[1].x * m[2].w * m[3].z +
           m[2].x * m[1].z * m[3].w - m[2].x * m[1].w * m[3].z -
           m[3].x * m[1].z * m[2].w + m[3].x * m[1].w * m[2].z;

    T z = +m[1].x * m[2].y * m[3].w - m[1].x * m[2].w * m[3].y -
           m[2].x * m[1].y * m[3].w + m[2].x * m[1].w * m[3].y +
           m[3].x * m[1].y * m[2].w - m[3].x * m[1].w * m[2].y;

    T w = -m[1].x * m[2].y * m[3].z + m[1].x * m[2].z * m[3].y +
           m[2].x * m[1].y * m[3].z - m[2].x * m[1].z * m[3].y -
           m[3].x * m[1].y * m[2].z + m[3].x * m[1].z * m[2].y;

    return m[0].x * x + m[0].y * y + m[0].z * z + m[0].w * w;
}

template <typename T>
constexpr Mat4<T> Mat4<T>::Transpose() const
{
    Mat4<T> r;

    r.m[0].x = m[0].x;
    r.m[0].y = m[1].x;
    r.m[0].z = m[2].x;
    r.m[0].w = m[3].x;

    r.m[1].x = m[0].y;
    r.m[1].y = m[1].y;
    r.m[1].z = m[2].y;
    r.m[1].w = m[3].y;

    r.m[2].x = m[0].z;
    r.m[2].y = m[1].z;
    r.m[2].z = m[2].z;
    r.m[2].w = m[3].z;

    r.m[3].x = m[0].w;
    r.m[3].y = m[1].w;
    r.m[3].z = m[2].w;
    r.m[3].w = m[3].w;

    return r;
}

template <typename T>
constexpr Mat4<T> Mat4<T>::Cofactor() const
{
    Mat4<T> r;

    r.m[0].x = +m[1].y * m[2].z * m[3].w - m[1].y * m[2].w * m[3].z -
                m[2].y * m[1].z * m[3].w + m[2].y * m[1].w * m[3].z +
                m[3].y * m[1].z * m[2].w - m[3].y * m[1].w * m[2].z;

    r.m[0].y = -m[1].x * m[2].z * m[3].w + m[1].x * m[2].w * m[3].z +
                m[2].x * m[1].z * m[3].w - m[2].x * m[1].w * m[3].z -
                m[3].x * m[1].z * m[2].w + m[3].x * m[1].w * m[2].z;

    r.m[0].z = +m[1].x * m[2].y * m[3].w - m[1].x * m[2].w * m[3].y -
                m[2].x * m[1].y * m[3].w + m[2].x * m[1].w * m[3].y +
                m[3].x * m[1].y * m[2].w - m[3].x * m[1].w * m[2].y;

    r.m[0].w = -m[1].x * m[2].y * m[3].z + m[1].x * m[2].z * m[3].y +
                m[2].x * m[1].y * m[3].z - m[2].x * m[1].z * m[3].y -
                m[3].x * m[1].y * m[2].z + m[3].x * m[1].z * m[2].y;

    r.m[1].x = -m[0].y * m[2].z * m[3].w + m[0].y * m[2].w * m[3].z +
                m[2].y * m[0].z * m[3].w - m[2].y * m[0].w * m[3].z -
                m[3].y * m[0].z * m[2].w + m[3].y * m[0].w * m[2].z;

    r.m[1].y = +m[0].x * m[2].z * m[3].w - m[0].x * m[2].w * m[3].z -
                m[2].x * m[0].z * m[3].w + m[2].x * m[0].w * m[3].z +
                m[3].x * m[0].z * m[2].w - m[3].x * m[0].w * m[2].z;

    r.m[1].z = -m[0].x * m[2].y * m[3].w + m[0].x * m[2].w * m[3].y +
                m[2].x * m[0].y * m[3].w - m[2].x * m[0].w * m[3].y -
                m[3].x * m[0].y * m[2].w + m[3].x * m[0].w * m[2].y;

    r.m[1].w = +m[0].x * m[2].y * m[3].z - m[0].x * m[2].z * m[3].y -
                m[2].x * m[0].y * m[3].z + m[2].x * m[0].z * m[3].y +
                m[3].x * m[0].y * m[2].z - m[3].x * m[0].z * m[2].y;

    r.m[2].x = +m[0].y * m[1].z * m[3].w - m[0].y * m[1].w * m[3].z -
                m[1].y * m[0].z * m[3].w + m[1].y * m[0].w * m[3].z +
                m[3].y * m[0].z * m[1].w - m[3].y * m[0].w * m[1].z;

    r.m[2].y = -m[0].x * m[1].z * m[3].w + m[0].x * m[1].w * m[3].z +
                m[1].x * m[0].z * m[3].w - m[1].x * m[0].w * m[3].z -
                m[3].x * m[0].z * m[1].w + m[3].x * m[0].w * m[1].z;

    r.m[2].z = +m[0].x * m[1].y * m[3].w - m[0].x * m[1].w * m[3].y -
                m[1].x * m[0].y * m[3].w + m[1].x * m[0].w * m[3].y +
                m[3].x * m[0].y * m[1].w - m[3].x * m[0].w * m[1].y;

    r.m[2].w = -m[0].x * m[1].y * m[3].z + m[0].x * m[1].z * m[3].y +
                m[1].x * m[0].y * m[3].z - m[1].x * m[0].z * m[3].y -
                m[3].x * m[0].y * m[1].z + m[3].x * m[0].z * m[1].y;

    r.m[3].x = -m[0].y * m[1].z * m[2].w + m[0].y * m[1].w * m[2].z +
                m[1].y * m[0].z * m[2].w - m[1].y * m[0].w * m[2].z -
                m[2].y * m[0].z * m[1].w + m[2].y * m[0].w * m[1].z;

    r.m[3].y = +m[0].x * m[1].z * m[2].w - m[0].x * m[1].w * m[2].z -
                m[1].x * m[0].z * m[2].w + m[1].x * m[0].w * m[2].z +
                m[2].x * m[0].z * m[1].w - m[2].x * m[0].w * m[1].z;

    r.m[3].z = -m[0].x * m[1].y * m[2].w + m[0].x * m[1].w * m[2].y +
                m[1].x * m[0].y * m[2].w - m[1].x * m[0].w * m[2].y -
                m[2].x * m[0].y * m[1].w + m[2].x * m[0].w * m[1].y;

    r.m[3].w = +m[0].x * m[1].y * m[2].z - m[0].x * m[1].z * m[2].y -
                m[1].x * m[0].y * m[2].z + m[1].x * m[0].z * m[2].y +
                m[2].x * m[0].y * m[1].z - m[2].x * m[0].z * m[1].y;

    return r;
}

template <typename T>
constexpr Mat4<T> Mat4<T>::Inverse() const
{
    T det = Determinant();
    return (T(1) / det) * Cofactor().Transpose();
}

template <typename T>
constexpr Mat4<T> Mat4<T>::Identity()
{
    return Mat4<T>(Vec4<T>::XAxis(), Vec4<T>::YAxis(), Vec4<T>::ZAxis(), Vec4<T>::WAxis());
}

/**
 * @brief Constructs a perspective projection matrix and its inverse.
 *
 * Returns a pair where the first element is the projection matrix and the second
 * element is its inverse. Handles both finite and infinite far plane cases.
 *
 * @param left   Left plane coordinate.
 * @param right  Right plane coordinate.
 * @param bottom Bottom plane coordinate.
 * @param top    Top plane coordinate.
 * @param nearDist Distance to the near plane (must be > 0).
 * @param farDist  Distance to the far plane; if less than or equal to `nearDist`,
 *                 an infinite far plane is used.
 * @return Pair of projection matrix and its inverse.
 */
template <typename T>
constexpr std::pair<Mat4<T>, Mat4<T>> Mat4<T>::Perspective(const T& left, const T& right, const T& bottom, const T& top,
    const T& nearDist, const T& farDist)
{
    Mat4<T> m, i;
    T x = (nearDist + nearDist) / (right - left);
    T y = (nearDist + nearDist) / (top - bottom);
    T a = (left + right) / (left - right);
    T b = (bottom + top) / (bottom - top);
    T c, d;

    if (farDist > nearDist)
    {
        c = nearDist / (nearDist - farDist);
        d = -farDist * c;
    }
    else
    {
        c = T(0);     // lim(farDist->inf)(c)
        d = nearDist; // lim(farDist->inf)(d)
    }

    m.m[0] = Vec4<T>(x,    T(0), T(0), T(0));
    m.m[1] = Vec4<T>(T(0), y,    T(0), T(0));
    m.m[2] = Vec4<T>(a,    b,    c,    T(1));
    m.m[3] = Vec4<T>(T(0), T(0), d,    T(0));

    i.m[0] = Vec4<T>(T(1) / x, T(0),     T(0), T(0));
    i.m[1] = Vec4<T>(T(0),     T(1) / y, T(0), T(0));
    i.m[2] = Vec4<T>(T(0),     T(0),     T(0), T(1) / d);
    i.m[3] = Vec4<T>(-a / x,   -b  / x,  T(1), -c / d);

    return std::make_pair(m, i);
}

/**
 * @brief Constructs a perspective projection matrix using width/height.
 *
 * Equivalent to calling the left/right/top/bottom overload with symmetric
 * extents derived from the given width and height.
 *
 * @param width    Width of the view volume.
 * @param height   Height of the view volume.
 * @param nearDist Distance to the near plane (must be > 0).
 * @param farDist  Distance to the far plane; if less than or equal to `nearDist`,
 *                 an infinite far plane is used.
 * @return Pair of projection matrix and its inverse.
 */
template <typename T>
constexpr std::pair<Mat4<T>, Mat4<T>> Mat4<T>::Perspective(const T& width, const T& height,
    const T& nearDist, const T& farDist)
{
    return Perspective(-width / T(2), width / T(2), -height / T(2), height / T(2), nearDist, farDist);
}

template <typename T>
inline std::pair<Mat4<T>, Mat4<T>> Mat4<T>::PerspectiveFov(const T& fovY, const T& widthOverHeight,
    const T& nearDist, const T& farDist)
{
    T y = nearDist * tan(fovY / T(2));
    T x = widthOverHeight * y;

    return Perspective(-x, x, -y, y, nearDist, farDist);
}

/**
 * @brief Constructs an orthographic projection matrix and its inverse.
 *
 * Returns a pair where the first element is the orthographic matrix and the second
 * element is its inverse.
 *
 * @param left     Left plane coordinate.
 * @param right    Right plane coordinate.
 * @param bottom   Bottom plane coordinate.
 * @param top      Top plane coordinate.
 * @param nearDist Distance to the near plane.
 * @param farDist  Distance to the far plane.
 * @return Pair of orthographic matrix and its inverse.
 */
template <typename T>
constexpr std::pair<Mat4<T>, Mat4<T>> Mat4<T>::Orthographic(const T& left, const T& right, const T& bottom, const T& top,
    const T& nearDist, const T& farDist)
{
    Mat4<T> m, i;
    T w = right - left;
    T h = top - bottom;
    T d = farDist - nearDist;

    T x = (left + right) / (left - right);
    T y = (bottom + top) / (bottom - top);
    T z = nearDist / (nearDist - farDist);

    m.m[0] = Vec4<T>(T(2) / w, T(0),     T(0),     T(0));
    m.m[1] = Vec4<T>(T(0),     T(2) / h, T(0),     T(0));
    m.m[2] = Vec4<T>(T(0),     T(0),     T(1) / d, T(0));
    m.m[3] = Vec4<T>(x,        y,        z,        T(1));

    i.m[0] = Vec4<T>(w / T(2),      T(0),          T(0),   T(0));
    i.m[1] = Vec4<T>(T(0),          h / T(2),      T(0),   T(0));
    i.m[2] = Vec4<T>(T(0),          T(0),          d,      T(0));
    i.m[3] = Vec4<T>(-w * x / T(2), -h * y / T(2), -d * z, T(1));

    return std::make_pair(m, i);
}

/**
 * @brief Constructs an orthographic projection matrix using width/height.
 *
 * Equivalent to calling the left/right/bottom/top overload with symmetric
 * extents derived from the given width and height.
 *
 * @param width    Width of the view volume.
 * @param height   Height of the view volume.
 * @param nearDist Distance to the near plane.
 * @param farDist  Distance to the far plane.
 * @return Pair of orthographic matrix and its inverse.
 */
template <typename T>
constexpr std::pair<Mat4<T>, Mat4<T>> Mat4<T>::Orthographic(const T& width, const T& height,
    const T& nearDist, const T& farDist)
{
    return Orthographic(-width / T(2), width / T(2), -height / T(2), height / T(2), nearDist, farDist);
}

template <typename T>
constexpr Mat4<T> abs(const Mat4<T>& v)
{
    return Mat4<T>(abs(v.m[0]), abs(v.m[1]), abs(v.m[2]), abs(v.m[3]));
}

template <typename T>
constexpr Mat4<T> min(const Mat4<T>& a, const Mat4<T>& b)
{
    return Mat4<T>(min(a.m[0], b.m[0]), min(a.m[1], b.m[1]), min(a.m[2], b.m[2]), min(a.m[3], b.m[3]));
}

template <typename T>
constexpr Mat4<T> max(const Mat4<T>& a, const Mat4<T>& b)
{
    return Mat4<T>(max(a.m[0], b.m[0]), max(a.m[1], b.m[1]), max(a.m[2], b.m[2]), max(a.m[3], b.m[3]));
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::Empty()
{
    Aabb3<T> r;
    r.bmin = Point3<T>(std::numeric_limits<T>::max());
    r.bmax = Point3<T>(std::numeric_limits<T>::lowest());
    return r;
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::Unit()
{
    return FromMinMax(Point3<T>(-1), Point3<T>(1));
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::UnitHalfZ()
{
    return FromMinMax(Point3<T>(T(-1), T(-1), T(0)), Point3<T>(1));
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::FromMinMax(const Point3<T>& min_, const Point3<T>& max_)
{
    Aabb3<T> r;
    r.bmin = min_;
    r.bmax = max_;
    return r;
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::FromCenterRadius(const Point3<T>& center, const Vec3<T>& radius)
{
    Aabb3<T> r;
    r.bmin = center - radius;
    r.bmax = center + radius;
    return r;
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::FromPoints(std::span<const Point3<T>> points)
{
    Aabb3<T> r = Empty();
    for (const auto& point : points)
    {
        r += point;
    }
    return r;
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::FromDisc(const Point3<T>& center, const Vec3<T>& normal, const T& radius)
{
    Vec3<T> half;
    T x2 = normal.x * normal.x;
    T y2 = normal.y * normal.y;
    T z2 = normal.z * normal.z;

    half.x = radius * sqrt(y2 + z2);
    half.y = radius * sqrt(z2 + x2);
    half.z = radius * sqrt(x2 + y2);

    return FromCenterRadius(center, half);
}

template <typename T>
constexpr Aabb3<T>& Aabb3<T>::operator+=(const Point3<T>& p)
{
    bmin.x = min(bmin.x, p.x);
    bmin.y = min(bmin.y, p.y);
    bmin.z = min(bmin.z, p.z);
    bmax.x = max(bmax.x, p.x);
    bmax.y = max(bmax.y, p.y);
    bmax.z = max(bmax.z, p.z);
    return *this;
}

template <typename T>
constexpr Aabb3<T>& Aabb3<T>::operator+=(const Aabb3& b)
{
    bmin.x = min(bmin.x, b.bmin.x);
    bmin.y = min(bmin.y, b.bmin.y);
    bmin.z = min(bmin.z, b.bmin.z);
    bmax.x = max(bmax.x, b.bmax.x);
    bmax.y = max(bmax.y, b.bmax.y);
    bmax.z = max(bmax.z, b.bmax.z);
    return *this;
}

template <typename T>
constexpr auto Aabb3<T>::IsEmpty() const
{
    return bmin.x > bmax.x || bmin.y > bmax.y || bmin.z > bmax.z;
}

template <typename T>
constexpr auto Aabb3<T>::Contains(const Point3<T>& p) const
{
    return (bmin.x <= p.x && p.x <= bmax.x) &&
           (bmin.y <= p.y && p.y <= bmax.y) &&
           (bmin.z <= p.z && p.z <= bmax.z);
}

template <typename T>
constexpr Aabb3<T> Aabb3<T>::Intersection(const Aabb3<T>& x, const Aabb3<T>& y)
{
    Aabb3 r;

    r.bmin = max(x.bmin, y.bmin);
    r.bmax = min(x.bmax, y.bmax);

    return r;
}

template <typename T>
constexpr Point3<T> Aabb3<T>::Min() const
{
    return bmin;
}

template <typename T>
constexpr Point3<T> Aabb3<T>::Max() const
{
    return bmax;
}

template <typename T>
constexpr Point3<T> Aabb3<T>::Center() const
{
    return bmin + Radius();
}

template <typename T>
constexpr Vec3<T> Aabb3<T>::Radius() const
{
    return (bmax - bmin) * T(0.5);
}

template <typename T>
constexpr T Aabb3<T>::SurfaceArea() const
{
    Vec3<T> d = Max() - Min();
    T a = d.x * d.y + d.y * d.z + d.z * d.x;
    return a + a;
}

template <typename T>
constexpr T Aabb3<T>::Volume() const
{
    Vec3<T> d = Max() - Min();
    return d.x * d.y * d.z;
}

template <typename T>
constexpr Affine3<T> Aabb3<T>::UnitTransform() const
{
    return Affine3<T>::ScaleTranslation(Radius(), Center() - Point3<T>::Origin());
}

template <typename T>
constexpr uint32_t Aabb3<T>::VisibleFaces(const Point3<T>& eyePos) const
{
    return collectSigns(eyePos.x - bmin.x, bmax.x - eyePos.x,
                        eyePos.y - bmin.y, bmax.y - eyePos.y,
                        eyePos.z - bmin.z, bmax.z - eyePos.z);
}

template <typename T>
constexpr Point3<T> Aabb3<T>::Corner(int index) const
{
    return Point3<T>((index & 1) == 0 ? bmin.x : bmax.x,
                     (index & 2) == 0 ? bmin.y : bmax.y,
                     (index & 4) == 0 ? bmin.z : bmax.z);
}

template <typename T>
constexpr T Aabb3<T>::Distance(const Vec4<T>& plane) const
{
    // farthest (most positive distance) vertex along the plane normal
    Point3<T> pvert;
    pvert.x = select(plane.x >= T(0), bmax.x, bmin.x);
    pvert.y = select(plane.y >= T(0), bmax.y, bmin.y);
    pvert.z = select(plane.z >= T(0), bmax.z, bmin.z);

    // nearest (most negative distance) vertex along the plane normal
    Point3<T> nvert;
    nvert.x = select(plane.x >= T(0), bmin.x, bmax.x);
    nvert.y = select(plane.y >= T(0), bmin.y, bmax.y);
    nvert.z = select(plane.z >= T(0), bmin.z, bmax.z);

    T pdist = dot(Vec4<T>(pvert), plane);
    T ndist = dot(Vec4<T>(nvert), plane);

    // If the distance to the near vert is positive, the distance to the box is the distance to the near vert.
    // If the distance to the near vert is negative and the distance to the far vert is positive, then the plane intersects the box.
    // Otherwise, the distance to the box is the distance to the far vert.
    return select(ndist >= T(0), ndist, min(pdist, T(0)));
}

template <typename T>
constexpr auto Aabb3<T>::Intersects(const Vec4<T>& plane) const
{
    return Distance(plane) == T(0);
}

template <typename T>
constexpr Aabb3<T> operator+(const Aabb3<T>& lhs, const Point3<T>& rhs)
{
    return Aabb3<T>(lhs) += rhs;
}

template <typename T>
constexpr Aabb3<T> operator+(const Aabb3<T>& lhs, const Aabb3<T>& rhs)
{
    return Aabb3<T>(lhs) += rhs;
}

template <typename T>
constexpr Aabb3<T> operator*(const Affine3<T>& lhs, const Aabb3<T>& rhs)
{
    Vec3f radius = rhs.Radius();
    Point3f center = rhs.Center();

    Point3f newCenter = lhs * center;
    Vec3f newRadius = abs(lhs.l) * radius;

    return Aabb3<T>::FromCenterRadius(newCenter, newRadius);
}

template <typename T>
constexpr Quat<T>::Quat(const Vec4<T>& v)
{
    x = T(v.x);
    y = T(v.y);
    z = T(v.z);
    w = T(v.w);
}

template <typename T>
template <typename U>
constexpr Quat<T>::Quat(const U& x_, const U& y_, const U& z_, const U& w_)
{
    x = T(x_);
    y = T(y_);
    z = T(z_);
    w = T(w_);
}

template <typename T>
inline Quat<T>::Quat(const Mat3<T>& m)
{
    T tr_x = max(T(0), T(1) + m.m[0].x - m.m[1].y - m.m[2].z);
    T tr_y = max(T(0), T(1) - m.m[0].x + m.m[1].y - m.m[2].z);
    T tr_z = max(T(0), T(1) - m.m[0].x - m.m[1].y + m.m[2].z);

    if (tr_x >= tr_y && tr_x >= tr_z)
    {
        T s = sqrt(tr_x) * T(2);
        x = s / T(4);
        y = (m.m[0].y + m.m[1].x) / s;
        z = (m.m[0].z + m.m[2].x) / s;
        w = (m.m[1].z - m.m[2].y) / s;
    }
    else if (tr_y >= tr_x && tr_y >= tr_z)
    {
        T s = sqrt(tr_y) * T(2);
        x = (m.m[0].y + m.m[1].x) / s;
        y = s / T(4);
        z = (m.m[1].z + m.m[2].y) / s;
        w = (m.m[2].x - m.m[0].z) / s;
    }
    else
    {
        T s = sqrt(tr_z) * T(2);
        x = (m.m[0].z + m.m[2].x) / s;
        y = (m.m[1].z + m.m[2].y) / s;
        z = s / T(4);
        w = (m.m[0].y - m.m[1].x) / s;
    }
}

template <typename T>
inline Quat<T> Quat<T>::Normalize() const
{
    T lensq = dot(*this, *this);
    T s = rsqrt(lensq);

    return Quat<T>(s * x, s * y, s * z, s * w);
}

template <typename T>
inline Quat<T> Quat<T>::NormalizeSafe() const
{
    return select(*this == Quat<T>(0, 0, 0, 0), *this, Normalize());
}

template <typename T>
constexpr Vec3<T> Quat<T>::Imaginary() const
{
    return Vec3<T>(x, y, z);
}

template <typename T>
constexpr T Quat<T>::Real() const
{
    return w;
}

template <typename T>
constexpr auto Quat<T>::IsIdentity()
{
    return abs(Real()) == T(1) && Imaginary() == Vec3<T>(0);
}

template <typename T>
constexpr inline Quat<T> Quat<T>::Identity()
{
    return Quat<T>(0, 0, 0, 1);
}

template <typename T>
inline Quat<T> Quat<T>::AxisAngle(const Vec3<T>& axis, const T& angle)
{
    T s = sin(angle / T(2));
    T c = cos(angle / T(2));

    return Quat<T>(s * axis.x, s * axis.y, s * axis.z, c);
}

// from and to are assumed to be unit length
template <typename T>
inline Quat<T> Quat<T>::FromTo(const Vec3<T>& from, const Vec3<T>& to)
{
    T d, s;

    d = dot(from, to);
    if (d <= T(-0.999))
    {
        // anti-parallel
        Vec3<T> axis = cross(Vec3<T>::XAxis(), from);
        if (axis.LengthSq() < T(0.001))
        {
            axis = cross(Vec3<T>::YAxis(), from);
        }

        s = rsqrt(axis.LengthSq());
        return Quat<T>(s * axis.x, s * axis.y, s * axis.z, 0.0f);
    }
    else
    {
        Vec3<T> axis = cross(from, to);
        s = rsqrt(T(2) + d + d);
        return Quat<T>(s * axis.x, s * axis.y, s * axis.z, T(0.5) / s);
    }
}

template <typename T>
inline Quat<T> Quat<T>::FromEuler(const T& x, const T& y, const T& z)
{
    T cx = cos(x / T(2));
    T sx = sin(x / T(2));
    T cy = cos(y / T(2));
    T sy = sin(y / T(2));
    T cz = cos(z / T(2));
    T sz = sin(z / T(2));

    Quat q;
    q.x = sx * cy * cz - cx * sy * sz;
    q.y = cx * sy * cz + sx * cy * sz;
    q.z = cx * cy * sz - sx * sy * cz;
    q.w = cx * cy * cz + sx * sy * sz;

    return q;
}

template <typename T>
inline Quat<T> Quat<T>::Nlerp(const Quat<T>& a, const Quat<T>& b, const T& t)
{
    return lerp(a, b, t).Normalize();
}

template <typename T>
inline Quat<T> Quat<T>::Slerp(const Quat<T>& a, const Quat<T>& b, const T& t)
{
    Quat<T> c;

    T d = dot(a, b);

    // If the dot product of `a` and `b` is < 0, the interpolation will take the long way around the sphere. To fix this negate `b`
    if (d < T(0))
    {
        c = -b;
        d = -d;
    }
    else
    {
        c = b;
    }

    // If the angle between `a` and `c` is 0, perform linear interpolation to avoid case where acos(angle) == 0
    if (d >= T(1))
    {
        return lerp(a, c, t);
    }
    else
    {
        T angle = acos(d);        
        QRE_ASSERT(angle != T(0));
        
        T reciprocalSinAngle = T(1) / sin(angle);
        return (a * (sin((T(1) - t) * angle)) + c * sin(t * angle)) * reciprocalSinAngle;
    }
}

template <typename T>
constexpr auto operator==(const Quat<T>& lhs, const Quat<T>& rhs)
{
    return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z && lhs.w == rhs.w;
}

template <typename T>
constexpr auto operator!=(const Quat<T>& lhs, const Quat<T>& rhs)
{
    return lhs.x != rhs.x || lhs.y != rhs.y || lhs.z != rhs.z || lhs.w != rhs.w;
}

template <typename T>
constexpr T& Quat<T>::operator[](size_t idx)
{
    QRE_ASSERT(idx < 4);  
    return *(&x + idx);
}

template <typename T>
constexpr const T& Quat<T>::operator[](size_t idx) const
{
    QRE_ASSERT(idx < 4);  
    return *(&x + idx);
}

template <typename T>
constexpr Quat<T>& Quat<T>::operator+=(const Quat<T>& rhs)
{
    x += rhs.x;
    y += rhs.y;
    z += rhs.z;
    w += rhs.w;

    return *this;
}

template <typename T>
constexpr Quat<T>& Quat<T>::operator-=(const Quat<T>& rhs)
{
    x -= rhs.x;
    y -= rhs.y;
    z -= rhs.z;
    w -= rhs.w;

    return *this;
}

template <typename T>
constexpr Quat<T>& Quat<T>::operator*=(const Quat<T>& rhs)
{
    Vec3<T> a = Imaginary();
    Vec3<T> b = rhs.Imaginary();

    Vec3<T> axis = cross(a, b);
    axis += a * rhs.w;
    axis += b * w;

    x = axis.x;
    y = axis.y;
    z = axis.z;
    w = w * rhs.w - dot(a, b);

    return *this;
}

template <typename T>
constexpr Quat<T>& Quat<T>::operator*=(const T& rhs)
{
    x *= rhs;
    y *= rhs;
    z *= rhs;
    w *= rhs;

    return *this;
}

template <typename T>
constexpr Quat<T> operator+(const Quat<T>& lhs, const Quat<T>& rhs)
{
    Quat<T> r = lhs;
    return r += rhs;
}

template <typename T>
constexpr Quat<T> operator-(const Quat<T>& lhs, const Quat<T>& rhs)
{
    Quat<T> r = lhs;
    return r -= rhs;
}

template <typename T>
constexpr Quat<T> operator*(const Quat<T>& lhs, const Quat<T>& rhs)
{
    Quat<T> r = lhs;
    return r *= rhs;
}

template <typename T>
constexpr Quat<T> operator*(const Quat<T>& lhs, const T& rhs)
{
    Quat<T> r = lhs;
    return r *= rhs;
}

template <typename T>
constexpr Quat<T> operator*(const T& lhs, const Quat<T>& rhs)
{
    Quat<T> r = rhs;
    return r *= lhs;
}

template <typename T>
constexpr Vec3<T> operator*(const Quat<T>& q, const Vec3<T>& v)
{
    Vec3<T> a = q.Imaginary();

    return v + T(2) * cross(a, cross(a, v) + q.w * v);
}

template <typename T>
constexpr Quat<T> operator-(const Quat<T>& q)
{
    return Quat<T>(-q.x, -q.y, -q.z, -q.w);
}

template <typename T>
constexpr T dot(const Quat<T>& a, const Quat<T>& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

template <typename T>
constexpr T PolygonArea(std::span<const Vec2<T>> verts)
{
    T area = 0;
    if (verts.size() > 2)
    {
        for (size_t i = 0; i < verts.size() - 1; ++i)
        {
            area += cross(verts[i], verts[i + 1]);
        }
        area += cross(verts[verts.size() - 1], verts[0]);
    }

    return area / T(2);
}

inline uint32_t FloatGetBits(float f)
{
#if defined(_M_X64) || defined(__x86_64__)
    // Should boil down to a single MOVD instruction
    return (uint32_t)_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(f)));
#else
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    return u;
#endif
}

inline float FloatSetBits(uint32_t u)
{
#if defined(_M_X64) || defined(__x86_64__)
    // Should boil down to a single MOVD instruction
    return _mm_cvtss_f32(_mm_castsi128_ps(_mm_cvtsi32_si128((int)u)));
#else
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
#endif
}

inline uint64_t DoubleGetBits(double f)
{
#if defined(_M_X64) || defined(__x86_64__)
    // Should boil down to a single MOVQ instruction
    return (uint64_t)_mm_cvtsi128_si64(_mm_castpd_si128(_mm_set_sd(f)));
#else
    uint64_t u;
    memcpy(&u, &f, sizeof(u));
    return u;
#endif
}

inline double DoubleSetBits(uint64_t u)
{
#if defined(_M_X64) || defined(__x86_64__)
    // Should boil down to a single MOVQ instruction
    return _mm_cvtsd_f64(_mm_castsi128_pd(_mm_cvtsi64_si128(int64_t(u))));
#else
    double f;
    memcpy(&f, &u, sizeof(f));
    return f;
#endif
}

constexpr int fls(uint64_t n)
{
#if defined(__GNUC__)
    if (!std::is_constant_evaluated())
    {
        return n ? 64 - __builtin_clzll(n) : 0;
    }
    else
#elif defined(_MSC_VER)
    if (!std::is_constant_evaluated())
    {
        unsigned long idx;
        if (_BitScanReverse64(&idx, n))
        {
            return idx + 1;
        }
        else
        {
            return 0;
        }
    }
    else
#endif
    {
        int idx = 64;
        for (uint64_t bit = 0x8000000000000000ull; bit != 0; bit >>= 1, --idx)
        {
            if ((n & bit) != 0)
            {
                return idx;
            }
        }
        return 0;
    }
}

constexpr int ffs(uint64_t n)
{
#if defined(__GNUC__)
    if (!std::is_constant_evaluated())
    {
        return __builtin_ffsll(n);
    }
    else
#elif defined(_MSC_VER)
    if (!std::is_constant_evaluated())
    {
        unsigned long idx;
        if (_BitScanForward64(&idx, n))
        {
            return idx + 1;
        }
        else
        {
            return 0;
        }
    }
    else
#endif
    {
        int idx = 1;
        for (uint64_t bit = 1; bit != 0; bit <<= 1, ++idx)
        {
            if ((n & bit) != 0)
            {
                return idx;
            }
        }
        return 0;
    }
}

constexpr int popcnt(uint64_t n)
{
#if defined(__GNUC__)
    if (!std::is_constant_evaluated())
    {
        return (int)__builtin_popcountll(n);
    }
    else
#elif defined(_MSC_VER)
    if (!std::is_constant_evaluated())
    {
        return (int)__popcnt64(n);
    }
    else
#endif
    {
        n = ((n & 0xaaaaaaaaaaaaaaaaull) >>  1) + (n & 0x5555555555555555ull);
        n = ((n & 0xccccccccccccccccull) >>  2) + (n & 0x3333333333333333ull);
        n = ((n & 0xf0f0f0f0f0f0f0f0ull) >>  4) + (n & 0x0f0f0f0f0f0f0f0full);
        n = ((n & 0xff00ff00ff00ff00ull) >>  8) + (n & 0x00ff00ff00ff00ffull);
        n = ((n & 0xffff0000ffff0000ull) >> 16) + (n & 0x0000ffff0000ffffull);
        n = ((n & 0xffffffff00000000ull) >> 32) + (n & 0x00000000ffffffffull);
        return int(n);
    }
}

inline Half::Half(float f)
{
    uint32_t i = FloatGetBits(f);
    uint16_t sign = (i >> 16) & 0x8000;
    i &= 0x7fffffff;

    uint16_t value;
    if (i > 0x47ffefff)
    {
        // Inf
        value = 0x7fff;
    }
    else
    {
        if (i < 0x38800000)
        {
            // subnormal
            int shift = 113 - (i >> 23);
            i = (0x800000 | (i & 0x7fffff)) >> shift;
        }
        else
        {
            i += 0xc8000000;
        }
        value = ((i + 0xfff + ((i >> 13) & 1)) >> 13) & 0x7fff;
    }

    val = sign | value;
}

inline Half::operator float() const
{
    uint32_t sign = (val & 0x8000) << 16;
    uint32_t mantissa = val & 0x03ff;
    uint32_t exponent;

    if ((val & 0x7c00) != 0)
    {
        exponent = uint32_t((val >> 10) & 0x1f);
    }
    else if (mantissa != 0)
    {
        exponent = 1;

        do
        {
            exponent--;
            mantissa <<= 1;
        }
        while ((mantissa & 0x0400) == 0);

        mantissa &= 0x03FF;
    }
    else
    {
        exponent = uint32_t(-112);
    }

    uint32_t result = sign | ((exponent + 112) << 23) | (mantissa << 13);
    return FloatSetBits(result);
}

template <typename T, typename U>
constexpr Point3<T> CatmullRomEvalPosition(
    const Point3<T>& p0,
    const Point3<T>& p1,
    const Point3<T>& p2,
    const Point3<T>& p3,
    const U&         t
)
{
    Point3<T> p;
    const U tt  = t * t;
    const U ttt = tt * t;

    const T a =        -ttt + T(2) * tt - t;
    const T b = T( 3) * ttt - T(5) * tt + T(2);
    const T c = T(-3) * ttt + T(4) * tt + t;
    const T d =         ttt -        tt;

    p = T(0.5) * (p0 * a + p1 * b + p2 * c + p3 * d);
    return p;
}

template <typename T, typename U>
constexpr Vec3<T> CatmullRomEvalTangent(
    const Point3<T>& p0,
    const Point3<T>& p1,
    const Point3<T>& p2,
    const Point3<T>& p3,
    const U&         t
)
{
    Vec3<T> l;
    const U tt  = t * t;

    const T a = T(-3) * tt + T( 4) * t - T(1);
    const T b = T( 9) * tt - T(10) * t;
    const T c = T(-9) * tt + T( 8) * t + T(1);
    const T d = T( 3) * tt - T( 2) * t;

    Point3<T> p;
    Point3<T> z = Point3<T>::Origin();
    p = T(0.5) * (p0 * a + p1 * b + p2 * c + p3 * d);
    l = (p - z);

    return l;
}

} //namespace math
} //namespace qre
