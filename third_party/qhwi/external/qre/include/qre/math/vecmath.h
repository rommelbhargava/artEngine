//
//  vecmath.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

/**
 * @file
 * @brief Comprehensive vector, matrix, and geometry utilities.
 *
 * This header defines a large collection of templated types for vectors,
 * points, matrices, quaternions, and related geometric operations. All types
 * are constexpr‑friendly where possible and are intended for high‑performance
 * graphics and simulation code.
 */
#ifndef QRE_VECMATH_H
#define QRE_VECMATH_H

#include <qre/common.h>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <utility>
#include <limits>

// Compatibility shim for older C++ standards: provide a minimal std::span implementation
// using std::vector as the underlying storage. This allows existing code that expects
// std::span to compile without requiring C++20 support.
#if defined(__cpp_lib_span) || __cplusplus >= 202002L
#    include <span>
#else
#    include <vector>

namespace std
{
template <typename T>
using span = std::vector<T>;
}
#endif

// Compatibility shim for environments where std::make_pair may be unavailable
// (e.g., pre-C++11 compilers). Provide a constexpr make_pair function.
#if __cplusplus < 201103L
template <typename T1, typename T2>
constexpr std::pair<T1, T2> make_pair(const T1& a, const T2& b)
{
    return std::pair<T1, T2>(a, b);
}
#endif

// define QRE_ENABLE_FAST_RSQRT to 0 to improve rsqrt precision at the expense of performance
// This is defined in utilities.cmake to ensure the converter app produces identical scene files on different machines
#ifndef QRE_ENABLE_FAST_RSQRT
#    define QRE_ENABLE_FAST_RSQRT 1
#endif

#ifndef M_PI
#    define M_PI 3.14159265358979323846
#endif
#ifndef M_PI_2
#    define M_PI_2 1.57079632679489661923
#endif
#ifndef M_TAU
#    define M_TAU 6.283185307179586477
#endif

/**
 * @brief Namespace for QRE math utilities.
 */
namespace qre
{
namespace math
{

// Half-precision float. For storage only.
/**
 * @brief Half‑precision floating‑point wrapper.
 *
 * Stores a 16‑bit representation of a float. Used for compact storage of
 * floating‑point data. Conversion to/from @c float is provided.
 */
struct Half
{
    uint16_t val;

    Half() = default;
    explicit Half(float f);

    operator float() const;
};

/**
 * @brief 2‑component vector.
 *
 * @tparam T Component type (e.g. @c float, @c double, @c int).
 *
 * Provides basic arithmetic, length, normalization, and utility functions.
 */
template <typename T>
struct Vec2
{
    T x;
    T y;

    constexpr Vec2() = default;

    template <typename U>
    explicit constexpr Vec2(const U& v);

    template <typename U>
    constexpr Vec2(const U& x_, const U& y_);

    template <typename U>
    explicit constexpr Vec2(const Vec2<U>& v);

    constexpr T& operator[](size_t idx);
    constexpr const T& operator[](size_t idx) const;

    constexpr Vec2& operator+=(const Vec2& rhs);
    constexpr Vec2& operator-=(const Vec2& rhs);
    constexpr Vec2& operator*=(const Vec2<T>& rhs);
    constexpr Vec2& operator/=(const Vec2<T>& rhs);
    constexpr Vec2& operator*=(const T&);
    constexpr Vec2& operator/=(const T&);

    [[nodiscard]] constexpr T LengthSq() const;
    [[nodiscard]] Vec2 Normalize() const;
    [[nodiscard]] Vec2 NormalizeSafe() const;
    [[nodiscard]] constexpr Vec2 Perp() const;

    static constexpr Vec2 XAxis();
    static constexpr Vec2 YAxis();
};

template <typename T>
constexpr auto operator==(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr auto operator!=(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator+(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator-(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator*(const T& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator/(const Vec2<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec2<T> operator/(const Vec2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator-(const Vec2<T>& v);

template <typename T>
constexpr Vec2<T> abs(const Vec2<T>& v);

template <typename T>
constexpr Vec2<T> min(const Vec2<T>& a, const Vec2<T>& b);

template <typename T>
constexpr Vec2<T> max(const Vec2<T>& a, const Vec2<T>& b);

template <typename T>
constexpr T dot(const Vec2<T>& a, const Vec2<T>& b);

template <typename T>
constexpr T cross(const Vec2<T>& a, const Vec2<T>& b);

/**
 * @brief 3‑component vector.
 *
 * @tparam T Component type.
 *
 * Includes cross product, dot product, and geometric utilities.
 */
template <typename T>
struct Vec3
{
    T x;
    T y;
    T z;

    constexpr Vec3() = default;

    template <typename U>
    explicit constexpr Vec3(const U& v);

    template <typename U>
    constexpr Vec3(const U& x_, const U& y_, const U& z_);

    template <typename U>
    explicit constexpr Vec3(const Vec3<U>& v);

    constexpr T& operator[](size_t idx);
    constexpr const T& operator[](size_t idx) const;

    constexpr Vec3& operator+=(const Vec3& rhs);
    constexpr Vec3& operator-=(const Vec3& rhs);
    constexpr Vec3& operator*=(const T&);
    constexpr Vec3& operator*=(const Vec3& rhs);
    constexpr Vec3& operator/=(const T&);
    constexpr Vec3& operator/=(const Vec3& rhs);

    [[nodiscard]] constexpr T LengthSq() const;
    [[nodiscard]] Vec3 Normalize() const;
    [[nodiscard]] Vec3 NormalizeSafe() const;
    [[nodiscard]] constexpr Vec2<T> xy() const;

    static constexpr Vec3 XAxis();
    static constexpr Vec3 YAxis();
    static constexpr Vec3 ZAxis();

    // Compute a vector perpendicular to the triangle formed by a, b, and c.
    // The length of the new vector is twice the area of the given triangle.
    static constexpr Vec3 Normal(const Vec3& a, const Vec3& b, const Vec3& c);
};

template <typename T>
constexpr auto operator==(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr auto operator!=(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator+(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator-(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec3<T> operator*(const T& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator/(const Vec3<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec3<T> operator/(const Vec3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator-(const Vec3<T>& v);

template <typename T>
constexpr Vec3<T> abs(const Vec3<T>& v);

template <typename T>
constexpr Vec3<T> min(const Vec3<T>& a, const Vec3<T>& b);

template <typename T>
constexpr Vec3<T> max(const Vec3<T>& a, const Vec3<T>& b);

template <typename T>
constexpr T dot(const Vec3<T>& a, const Vec3<T>& b);

template <typename T>
constexpr Vec3<T> cross(const Vec3<T>& a, const Vec3<T>& b);

template <typename T>
constexpr Vec3<T> reflect(const Vec3<T>& incident, const Vec3<T>& normal);

/**
 * @brief 3‑component point.
 *
 * @tparam T Coordinate type.
 *
 * Represents a point in 3‑D space and provides arithmetic with vectors.
 */
template <typename T>
struct Point3
{
    T x;
    T y;
    T z;

    constexpr Point3() = default;

    template <typename U>
    explicit constexpr Point3(const U& v);

    template <typename U>
    constexpr Point3(const U& x_, const U& y_, const U& z_);

    template <typename U>
    explicit constexpr Point3(const Point3<U>& v);

    constexpr Point3& operator+=(const Point3& rhs);
    constexpr Point3& operator+=(const Vec3<T>& rhs);
    constexpr Point3& operator-=(const Vec3<T>& rhs);
    constexpr Point3& operator*=(const T&);

    static constexpr Point3 Origin();
    static constexpr T DistSq(const Point3& a, const Point3& b);
    static constexpr Vec3<T> Normal(const Point3& p0, const Point3& p1, const Point3& p2);
};

template <typename T>
constexpr auto operator==(const Point3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr auto operator!=(const Point3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Point3<T> operator+(const Point3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator-(const Point3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Point3<T> operator*(const Point3<T>& lhs, const T& rhs);

template <typename T>
constexpr Point3<T> operator*(const T& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Point3<T> operator-(const Point3<T>& v);

template <typename T>
constexpr Point3<T> abs(const Point3<T>& v);

/**
 * @brief 4‑component vector.
 *
 * @tparam T Component type.
 *
 * Used for homogeneous coordinates, colors, and SIMD‑friendly data.
 */
template <typename T>
struct Vec4
{
    T x;
    T y;
    T z;
    T w;

    constexpr Vec4() = default;

    template <typename U>
    explicit constexpr Vec4(const U& v);

    template <typename U>
    constexpr Vec4(const U& x_, const U& y_, const U& z_, const U& w_);

    template <typename U>
    explicit constexpr Vec4(const Vec4<U>& v);

    constexpr Vec4(const Vec2<T>& v);
    constexpr Vec4(const Vec3<T>& v);
    constexpr Vec4(const Point3<T>& p);

    constexpr T& operator[](size_t idx);
    constexpr const T& operator[](size_t idx) const;

    constexpr Vec4& operator+=(const Vec4& rhs);
    constexpr Vec4& operator-=(const Vec4& rhs);
    constexpr Vec4& operator*=(const T&);
    constexpr Vec4& operator/=(const T&);
    constexpr Vec4& operator*=(const Vec4& rhs);
    constexpr Vec4& operator/=(const Vec4& rhs);

    [[nodiscard]] constexpr T LengthSq() const;
    [[nodiscard]] Vec4 Normalize() const;
    [[nodiscard]] Vec4 NormalizeSafe() const;
    [[nodiscard]] Vec4 NormalizePlane() const;
    [[nodiscard]] Vec4 NormalizePlaneSafe() const;
    [[nodiscard]] constexpr Vec2<T> xy() const;
    [[nodiscard]] constexpr Vec3<T> xyz() const;
    [[nodiscard]] constexpr Vec4<T> Euclidean() const;

    static constexpr Vec4 XAxis();
    static constexpr Vec4 YAxis();
    static constexpr Vec4 ZAxis();
    static constexpr Vec4 WAxis();

    // Constructs a plane from a point and normal. The resulting plane is normalized if normal is unit length.
    static constexpr Vec4 Plane(const Point3<T>& point, const Vec3<T>& normal);

    // Constructs a plane from three points. The resulting plane is NOT normalized.
    static constexpr Vec4 Plane(const Point3<T>& p0, const Point3<T>& p1, const Point3<T>& p2);
};

template <typename T>
constexpr auto operator==(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr auto operator!=(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator+(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator-(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec4<T> operator*(const T& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator/(const Vec4<T>& lhs, const T& rhs);

template <typename T>
constexpr Vec4<T> operator/(const Vec4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator-(const Vec4<T>& v);

template <typename T>
constexpr Vec4<T> abs(const Vec4<T>& v);

template <typename T>
constexpr Vec4<T> min(const Vec4<T>& a, const Vec4<T>& b);

template <typename T>
constexpr Vec4<T> max(const Vec4<T>& a, const Vec4<T>& b);

template <typename T>
constexpr T dot(const Vec4<T>& a, const Vec4<T>& b);

template <typename T>
struct Quat;

/**
 * @brief 2×2 matrix.
 *
 * @tparam T Component type.
 *
 * Supports multiplication, transpose, determinant, and inversion.
 */
template <typename T>
struct Mat2
{
    Vec2<T> m[2];

    constexpr Mat2() = default;
    constexpr Mat2(const Vec2<T>& v0, const Vec2<T>& v1);

    constexpr Mat2& operator*=(const Mat2& rhs);
    constexpr Mat2& operator*=(const T&);
    constexpr Mat2& operator/=(const T&);

    [[nodiscard]] constexpr T Determinant() const;
    [[nodiscard]] constexpr Mat2 Transpose() const;
    [[nodiscard]] constexpr Mat2 Cofactor() const;
    [[nodiscard]] constexpr Mat2 Inverse() const;

    static constexpr Mat2 Identity();
    static Mat2 Rotation(const T& angle);
    static Mat2 constexpr Scale(const T& scaleX, const T& scaleY);
    static Mat2 constexpr Scale(const Vec2<T>& scale);
    static Mat2 ScaleRotation(const Vec2<T>& scale, const T& angle);
};

template <typename T>
constexpr auto operator==(const Mat2<T>& lhs, const Mat2<T>& rhs);

template <typename T>
constexpr auto operator!=(const Mat2<T>& lhs, const Mat2<T>& rhs);

template <typename T>
constexpr Mat2<T> operator*(const Mat2<T>& lhs, const T& rhs);

template <typename T>
constexpr Mat2<T> operator*(const T& lhs, const Mat2<T>& rhs);

template <typename T>
constexpr Mat2<T> operator*(const Mat2<T>& lhs, const Mat2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator*(const Mat2<T>& lhs, const Vec2<T>& rhs);

template <typename T>
constexpr Vec2<T> operator*(const Vec2<T>& lhs, const Mat2<T>& rhs);

template <typename T>
constexpr Mat2<T> operator-(const Mat2<T>& v);

template <typename T>
constexpr Mat2<T> abs(const Mat2<T>& v);

template <typename T>
constexpr Mat2<T> min(const Mat2<T>& a, const Mat2<T>& b);

template <typename T>
constexpr Mat2<T> max(const Mat2<T>& a, const Mat2<T>& b);

/**
 * @brief 3×3 matrix.
 *
 * @tparam T Component type.
 *
 * Used for linear transformations in 3‑D space.
 */
template <typename T>
struct Mat3
{
    Vec3<T> m[3];

    constexpr Mat3() = default;
    constexpr Mat3(const Vec3<T>& v0, const Vec3<T>& v1, const Vec3<T>& v2);

    constexpr Mat3& operator*=(const Mat3& rhs);
    constexpr Mat3& operator*=(const T&);
    constexpr Mat3& operator/=(const T&);

    [[nodiscard]] constexpr T Determinant() const;
    [[nodiscard]] constexpr Mat3 Transpose() const;
    [[nodiscard]] constexpr Mat3 Cofactor() const;
    [[nodiscard]] constexpr Mat3 Inverse() const;

    static Mat3 constexpr Identity();
    static Mat3 Rotation(const Vec3<T>& axis, const T& angle);
    static Mat3 Rotation(const Vec3<T>& from, const Vec3<T>& to);
    static Mat3 Rotation(const Quat<T>& q);
    static Mat3 RotationX(const T& angle);
    static Mat3 RotationY(const T& angle);
    static Mat3 RotationZ(const T& angle);
    static Mat3 RotationZYX(const T& angleX, const T& angleY, const T& angleZ);
    static constexpr Mat3 Scale(const T& scaleX, const T& scaleY, const T& scaleZ);
    static constexpr Mat3 Scale(const Vec3<T>& scale);
    static Mat3 ScaleRotation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle);
    static Mat3 ScaleRotation(const Vec3<T>& scale, const Quat<T>& q);
};

template <typename T>
constexpr auto operator==(const Mat3<T>& lhs, const Mat3<T>& rhs);

template <typename T>
constexpr auto operator!=(const Mat3<T>& lhs, const Mat3<T>& rhs);

template <typename T>
constexpr Mat3<T> operator*(const Mat3<T>& lhs, const T& rhs);

template <typename T>
constexpr Mat3<T> operator*(const T& lhs, const Mat3<T>& rhs);

template <typename T>
constexpr Mat3<T> operator*(const Mat3<T>& lhs, const Mat3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Mat3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Vec3<T>& lhs, const Mat3<T>& rhs);

template <typename T>
constexpr Mat3<T> operator-(const Mat3<T>& v);

template <typename T>
constexpr Mat3<T> abs(const Mat3<T>& v);

template <typename T>
constexpr Mat3<T> min(const Mat3<T>& a, const Mat3<T>& b);

template <typename T>
constexpr Mat3<T> max(const Mat3<T>& a, const Mat3<T>& b);

// 3D affine transformation: Acts as a 4x4 matrix with a fourth row of (0, 0, 0, 1)
/**
 * @brief 3‑D affine transformation (4×4 matrix with last row (0,0,0,1)).
 *
 * @tparam T Component type.
 *
 * Encapsulates linear transformation and translation.
 */
template <typename T>
struct Affine3
{
    Mat3<T> l;   // linear portion
    Point3<T> t; // translation portion

    constexpr Affine3() = default;
    constexpr Affine3(const Vec3<T>& v0, const Vec3<T>& v1, const Vec3<T>& v2, const Point3<T>& v3);
    explicit constexpr Affine3(const Mat3<T>& basis, const Point3<T>& origin = Point3<T>::Origin());

    Affine3& operator*=(const Affine3& rhs);

    [[nodiscard]] constexpr T Determinant() const;
    [[nodiscard]] constexpr Affine3 Cofactor() const;     // NOTE: not a true cofactor matrix, but sufficient for transforming normals and tangents
    [[nodiscard]] constexpr Affine3 RigidInverse() const; // Faster than Inverse, if there is no scaling or reflection
    [[nodiscard]] constexpr Affine3 Inverse() const;
    constexpr void StoreTransposed(T* dst) const; // Store transposed (row-major). Useful for uploading to a shader
    constexpr void ExtractScaleRotationTranslation(Vec3<T>* scale, Quat<T>* q, Point3<T>* tr) const;

    [[nodiscard]] static constexpr Affine3 LoadTransposed(const T* src); // Load a row major matrix back into Affine3
    static constexpr Affine3 Identity();
    static constexpr Affine3 Translation(const T& x, const T& y, const T& z);
    static constexpr Affine3 Translation(const Vec3<T>& tr);
    static Affine3 Rotation(const Vec3<T>& axis, const T& angle);
    static Affine3 Rotation(const Vec3<T>& from, const Vec3<T>& to);
    static Affine3 Rotation(const Quat<T>& q);
    static Affine3 RotationX(const T& angle);
    static Affine3 RotationY(const T& angle);
    static Affine3 RotationZ(const T& angle);
    static constexpr Affine3 Scale(const T& scaleX, const T& scaleY, const T& scaleZ);
    static constexpr Affine3 Scale(const Vec3<T>& scale);
    static Affine3 ScaleRotation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle);
    static Affine3 ScaleRotation(const Vec3<T>& scale, const Quat<T>& q);
    static constexpr Affine3 ScaleTranslation(const Vec3<T>& scale, const Vec3<T>& tr);
    static Affine3 ScaleRotationTranslation(const Vec3<T>& scale, const Vec3<T>& axis, const T& angle, const Vec3<T>& tr);
    static Affine3 ScaleRotationTranslation(const Vec3<T>& scale, const Quat<T>& q, const Vec3<T>& tr);
    static Affine3 ScaleRotationTranslation(const Vec3<T>& scale, const Quat<T>& q, const Point3<T>& tr);
};

template <typename T>
constexpr auto operator==(const Affine3<T>& lhs, const Affine3<T>& rhs);

template <typename T>
constexpr auto operator!=(const Affine3<T>& lhs, const Affine3<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Affine3<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Point3<T> operator*(const Affine3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Affine3<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Affine3<T>& rhs);

template <typename T>
constexpr Affine3<T> operator-(const Affine3<T>& v);

template <typename T>
constexpr Affine3<T> abs(const Affine3<T>& v);

/**
 * @brief 4×4 matrix.
 *
 * @tparam T Component type.
 *
 * Used for homogeneous transformations, projection, and view matrices.
 */
template <typename T>
struct Mat4
{
    Vec4<T> m[4];

    constexpr Mat4() = default;
    constexpr Mat4(const Vec4<T>& v0, const Vec4<T>& v1, const Vec4<T>& v2, const Vec4<T>& v3);
    explicit constexpr Mat4(const Mat3<T>& m_);
    explicit constexpr Mat4(const Affine3<T>& m_);

    constexpr Mat4& operator*=(const Mat4& rhs);
    constexpr Mat4& operator*=(const Affine3<T>& rhs);
    constexpr Mat4& operator*=(const T&);
    constexpr Mat4& operator/=(const T&);

    [[nodiscard]] constexpr T Determinant() const;
    [[nodiscard]] constexpr Mat4 Transpose() const;
    [[nodiscard]] constexpr Mat4 Cofactor() const;
    [[nodiscard]] constexpr Mat4 Inverse() const;

    static constexpr Mat4 Identity();

    // Non-parity (i.e. left-handed) projection matrices. Z is set up as reversed, half-range depth (near => 1, far => 0).
    // For perspective functions, if farDist <= nearDist, uses infinite far Z.
    // Return value is a pair of matrices: the desired matrix (first) and its inverse (second)
    static constexpr std::pair<Mat4, Mat4> Perspective(const T& left, const T& right, const T& bottom, const T& top, const T& nearDist, const T& farDist = T(0));
    static constexpr std::pair<Mat4, Mat4> Perspective(const T& width, const T& height, const T& nearDist, const T& farDist = T(0));
    static inline std::pair<Mat4, Mat4> PerspectiveFov(const T& fovY, const T& widthOverHeight, const T& nearDist, const T& farDist = T(0));

    static constexpr std::pair<Mat4, Mat4> Orthographic(const T& left, const T& right, const T& bottom, const T& top, const T& nearDist, const T& farDist);
    static constexpr std::pair<Mat4, Mat4> Orthographic(const T& width, const T& height, const T& nearDist, const T& farDist);
};

template <typename T>
constexpr auto operator==(const Mat4<T>& lhs, const Mat4<T>& rhs);

template <typename T>
constexpr auto operator!=(const Mat4<T>& lhs, const Mat4<T>& rhs);

template <typename T>
constexpr Mat4<T> operator*(const Mat4<T>& lhs, const Mat4<T>& rhs);

template <typename T>
constexpr Mat4<T> operator*(const Affine3<T>& lhs, const Mat4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Vec3<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Mat4<T>& lhs, const Vec4<T>& rhs);

template <typename T>
constexpr Vec4<T> operator*(const Vec4<T>& lhs, const Mat4<T>& rhs);

template <typename T>
constexpr Mat4<T> operator-(const Mat4<T>& v);

template <typename T>
constexpr Mat4<T> abs(const Mat4<T>& v);

template <typename T>
constexpr Mat4<T> min(const Mat4<T>& a, const Mat4<T>& b);

template <typename T>
constexpr Mat4<T> max(const Mat4<T>& a, const Mat4<T>& b);

/**
 * @brief Axis‑aligned bounding box in 3‑D.
 *
 * @tparam T Coordinate type.
 *
 * Provides utilities for containment, intersection, and geometry queries.
 */
template <typename T>
struct Aabb3
{
    enum Face
    {
        Face_NegX = 0b000001,
        Face_PosX = 0b000010,
        Face_NegY = 0b000100,
        Face_PosY = 0b001000,
        Face_NegZ = 0b010000,
        Face_PosZ = 0b100000
    };

    Point3<T> bmin;
    Point3<T> bmax;

    static constexpr Aabb3 Empty();
    static constexpr Aabb3 Unit();      //[-1,1]^3
    static constexpr Aabb3 UnitHalfZ(); //[-1,1]^2,[0,1]
    static constexpr Aabb3 FromMinMax(const Point3<T>& min_, const Point3<T>& max_);
    static constexpr Aabb3 FromCenterRadius(const Point3<T>& center, const Vec3<T>& radius);
    static constexpr Aabb3 FromPoints(std::span<const Point3<T>> points);
    static constexpr Aabb3 FromDisc(const Point3<T>& center, const Vec3<T>& normal, const T& radius);

    static constexpr Aabb3 Intersection(const Aabb3& x, const Aabb3& y);

    constexpr Aabb3& operator+=(const Point3<T>& p);
    constexpr Aabb3& operator+=(const Aabb3& p);

    [[nodiscard]] constexpr auto IsEmpty() const;
    [[nodiscard]] constexpr auto Contains(const Point3<T>& p) const;
    [[nodiscard]] constexpr Point3<T> Min() const;
    [[nodiscard]] constexpr Point3<T> Max() const;
    [[nodiscard]] constexpr Point3<T> Center() const;
    [[nodiscard]] constexpr Vec3<T> Radius() const;
    [[nodiscard]] constexpr T SurfaceArea() const;
    [[nodiscard]] constexpr T Volume() const;

    // Returns an affine transform that maps a unit AABB centered at the origin to this AABB.
    [[nodiscard]] constexpr Affine3<T> UnitTransform() const;

    [[nodiscard]] constexpr uint32_t VisibleFaces(const Point3<T>& eyePos) const;

    // Returns the ith corner of the box, modulo 8:
    //
    //      6--------7
    //     /|       /|
    //    / |      / |      +z
    //   4--------5  |      | +y
    //   |  2-----|--3      |/
    //   | /      | /       +--+x
    //   |/       |/
    //   0--------1
    //
    [[nodiscard]] constexpr Point3<T> Corner(int index) const;

    // Signed distance from a plane to the box
    [[nodiscard]] constexpr T Distance(const Vec4<T>& plane) const;
    [[nodiscard]] constexpr auto Intersects(const Vec4<T>& plane) const;
};

template <typename T>
constexpr Aabb3<T> operator+(const Aabb3<T>& lhs, const Point3<T>& rhs);

template <typename T>
constexpr Aabb3<T> operator+(const Aabb3<T>& lhs, const Aabb3<T>& rhs);

template <typename T>
constexpr Aabb3<T> operator*(const Affine3<T>& lhs, const Aabb3<T>& rhs);

/**
 * @brief Quaternion representing rotation.
 *
 * @tparam T Component type.
 *
 * Provides rotation operations, normalization, and conversion to/from matrices.
 */
template <typename T>
struct Quat
{
    T x;
    T y;
    T z;
    T w;

    Quat() = default;

    template <typename U>
    constexpr Quat(const U& x_, const U& y_, const U& z_, const U& w_);
    explicit inline Quat(const Mat3<T>& m);
    explicit constexpr Quat(const Vec4<T>& v); // v.w contains the real component

    [[nodiscard]] Quat Normalize() const;
    [[nodiscard]] Quat NormalizeSafe() const;
    [[nodiscard]] constexpr Vec3<T> Imaginary() const;
    [[nodiscard]] constexpr T Real() const;
    [[nodiscard]] constexpr auto IsIdentity();

    constexpr T& operator[](size_t idx);
    constexpr const T& operator[](size_t idx) const;

    constexpr Quat& operator+=(const Quat& rhs);
    constexpr Quat& operator-=(const Quat& rhs);
    constexpr Quat& operator*=(const Quat& rhs);
    constexpr Quat& operator*=(const T& rhs);

    static constexpr Quat Identity();
    static Quat FromTo(const Vec3<T>& from, const Vec3<T>& to);
    static Quat AxisAngle(const Vec3<T>& axis, const T& angle);
    static Quat FromEuler(const T& x, const T& y, const T& z);

    static Quat Nlerp(const Quat& a, const Quat& b, const T& t);
    static Quat Slerp(const Quat& a, const Quat& b, const T& t);
};

template <typename T>
constexpr auto operator==(const Quat<T>& lhs, const Quat<T>& rhs);

template <typename T>
constexpr auto operator!=(const Quat<T>& lhs, const Quat<T>& rhs);

template <typename T>
constexpr Quat<T> operator+(const Quat<T>& lhs, const Quat<T>& rhs);

template <typename T>
constexpr Quat<T> operator-(const Quat<T>& lhs, const Quat<T>& rhs);

template <typename T>
constexpr Quat<T> operator*(const Quat<T>& lhs, const Quat<T>& rhs);

template <typename T>
constexpr Quat<T> operator*(const Quat<T>& lhs, const T& rhs);

template <typename T>
constexpr Quat<T> operator*(const T& lhs, const Quat<T>& rhs);

template <typename T>
constexpr Vec3<T> operator*(const Quat<T>& q, const Vec3<T>& v);

template <typename T>
constexpr Quat<T> operator-(const Quat<T>& q);

template <typename T>
constexpr T dot(const Quat<T>& a, const Quat<T>& b);

// 1 / sqrt(x)
template <typename T>
T rsqrt(const T& x);

#if QRE_ENABLE_FAST_RSQRT
float rsqrt(float x);
#endif

// Accumulates the sign bits of 8 values into a uint8_t such that bit i is set if xi < 0.
template <typename T>
constexpr uint8_t collectSigns(const T& x0,
                               const T& x1 = T(0),
                               const T& x2 = T(0),
                               const T& x3 = T(0),
                               const T& x4 = T(0),
                               const T& x5 = T(0),
                               const T& x6 = T(0),
                               const T& x7 = T(0));

template <typename T>
constexpr T min(const T& x, const T& y);

template <typename T>
constexpr T min(const T& x, const T& y, const T& z);

template <typename T>
constexpr T max(const T& x, const T& y);

template <typename T>
constexpr T max(const T& x, const T& y, const T& z);

template <typename T>
constexpr T mid(const T& x, const T& y, const T& z);

template <typename T>
constexpr T select(bool predicate, const T& consequent, const T& alternative);

template <typename T>
T nabs(const T& x);

template <typename T>
T signum(const T& x);

template <typename T>
constexpr T clamp(const T& x, const T& mn, const T& mx);

template <typename T>
constexpr T saturate(const T& x);

template <typename T, typename U>
constexpr T lerp(const T& a, const T& b, const U& t);

// Returns the fractional part of x, always in the range [0, 1), i.e.: x - floor(x)
template <typename T>
T frac(const T& x);

// Calculates the signed area of a polygon. Negatively-wound polys will have a negative area.
template <typename T>
constexpr T PolygonArea(std::span<const Vec2<T>> verts);

inline uint32_t FloatGetBits(float f);
inline float FloatSetBits(uint32_t u);

inline uint64_t DoubleGetBits(double f);
inline double DoubleSetBits(uint64_t u);

// Returns the 1-based index of the most significant bit set, or 0 if no bits set.
constexpr int fls(uint64_t n);

// Returns the 1-based index of the least significant bit set, or 0 if no bits set.
constexpr int ffs(uint64_t n);

// Returns the number of set bits.
constexpr int popcnt(uint64_t n);

template <typename T>
constexpr Vec3<T> RgbToHsv(const Vec3<T>& rgb);

template <typename T>
constexpr Vec3<T> HsvToRgb(const Vec3<T>& hsv);

// Evaluate the position of a Catmull-Rom spline at time t
template <typename T, typename U>
constexpr Point3<T> CatmullRomEvalPosition(const Point3<T>& p0, const Point3<T>& p1, const Point3<T>& p2, const Point3<T>& p3, const U& t);

// Evaluate the tangent of a Catmull-Rom spline at time t
template <typename T, typename U>
constexpr Vec3<T> CatmullRomEvalTangent(const Point3<T>& p0, const Point3<T>& p1, const Point3<T>& p2, const Point3<T>& p3, const U& t);

using std::abs;
using std::acos;
using std::asin;
using std::atan;
using std::atan2;
using std::ceil;
using std::copysign;
using std::cos;
using std::floor;
using std::lround;
using std::pow;
using std::round;
using std::sin;
using std::sqrt;
using std::tan;
using std::trunc;

using Vec2f = Vec2<float>;
using Vec3f = Vec3<float>;
using Vec4f = Vec4<float>;

using Mat2f = Mat2<float>;
using Mat3f = Mat3<float>;
using Mat4f = Mat4<float>;

using Affine3f = Affine3<float>;
using Point3f = Point3<float>;
using Aabb3f = Aabb3<float>;
using Quatf = Quat<float>;

using Vec2d = Vec2<double>;
using Vec3d = Vec3<double>;
using Vec4d = Vec4<double>;

using Mat2d = Mat2<double>;
using Mat3d = Mat3<double>;
using Mat4d = Mat4<double>;

using Affine3d = Affine3<double>;
using Point3d = Point3<double>;
using Aabb3d = Aabb3<double>;
using Quatd = Quat<double>;

using Vec2h = Vec2<Half>;
using Vec4h = Vec4<Half>;

} //namespace math
} //namespace qre

#include "vecmath.inl"

#endif //QRE_VECMATH_H
