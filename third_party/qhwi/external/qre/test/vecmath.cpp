//
//  vecmath.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/math/vecmath.h>

TEST(vecmath, reflect)
{
    qre::math::Vec3f zeros = { 0.0f, 0.0f, 0.0f };
    qre::math::Vec3f a = { 1.0f, 1.5f, 2.0f };
    qre::math::Vec3f b = { -1.5f, 4.0f, 0.5f };
    qre::math::Vec3f aSame = { -13.5f, -20.25f, -27.0f };
    qre::math::Vec3f bSame = { 54.0f, -144.0f, -18.0f };
    qre::math::Vec3f a_b = { 17.5f, -42.5f, -3.5f };
    qre::math::Vec3f b_a = { -12.5f, -12.5f, -21.5f };

    EXPECT_EQ(qre::math::reflect(zeros, zeros), zeros);
    EXPECT_EQ(qre::math::reflect(zeros, a), zeros);
    EXPECT_EQ(qre::math::reflect(a, zeros), a);
    EXPECT_EQ(qre::math::reflect(b, zeros), b);
    EXPECT_EQ(qre::math::reflect(a, a), aSame);
    EXPECT_EQ(qre::math::reflect(b, b), bSame);
    EXPECT_EQ(qre::math::reflect(a, b), a_b);
    EXPECT_EQ(qre::math::reflect(b, a), b_a);
    EXPECT_NE(qre::math::reflect(aSame, bSame), a);
    EXPECT_NE(qre::math::reflect(a, b), aSame);

    EXPECT_EQ(reflect(qre::math::Vec3f(-1, -1, 0), qre::math::Vec3f(-1, 0, 0)), qre::math::Vec3f(1, -1, 0));
    EXPECT_EQ(reflect(qre::math::Vec3f(-1, -1, 0), qre::math::Vec3f(1, 0, 0)), qre::math::Vec3f(1, -1, 0));
    EXPECT_EQ(reflect(qre::math::Vec3f(-1, -1, 0), qre::math::Vec3f(0, 1, 0)), qre::math::Vec3f(-1, 1, 0));
    EXPECT_EQ(reflect(qre::math::Vec3f(-1, -1, 0), qre::math::Vec3f(0, 0, 1)), qre::math::Vec3f(-1, -1, 0));
    EXPECT_EQ(reflect(qre::math::Vec3f(-1, -1, 0), qre::math::Vec3f(0, 0, 0)), qre::math::Vec3f(-1, -1, 0));
}

TEST(vecmath, mid)
{
    EXPECT_EQ(qre::math::mid(1, 2, 3), 2);
    EXPECT_EQ(qre::math::mid(1, 3, 2), 2);
    EXPECT_EQ(qre::math::mid(2, 1, 3), 2);
    EXPECT_EQ(qre::math::mid(2, 3, 1), 2);
    EXPECT_EQ(qre::math::mid(3, 2, 1), 2);
    EXPECT_EQ(qre::math::mid(3, 1, 2), 2);
    EXPECT_EQ(qre::math::mid(1, 2, 2), 2);
    EXPECT_EQ(qre::math::mid(2, 2, 2), 2);
    EXPECT_EQ(qre::math::mid(3, 2, 2), 2);
}

TEST(vecmath, popcnt)
{
    // constexpr path
    static_assert(qre::math::popcnt(0) == 0);
    static_assert(qre::math::popcnt(1) == 1);
    static_assert(qre::math::popcnt(2) == 1);
    static_assert(qre::math::popcnt(3) == 2);
    static_assert(qre::math::popcnt(0x1010101010101010ull) == 8);
    static_assert(qre::math::popcnt(0x0101010101010101ull) == 8);
    static_assert(qre::math::popcnt(UINT64_MAX) == 64);

    // non-constexpr path
    EXPECT_EQ(qre::math::popcnt(0), 0);
    EXPECT_EQ(qre::math::popcnt(1), 1);
    EXPECT_EQ(qre::math::popcnt(2), 1);
    EXPECT_EQ(qre::math::popcnt(3), 2);
    EXPECT_EQ(qre::math::popcnt(0x1010101010101010ull), 8);
    EXPECT_EQ(qre::math::popcnt(0x0101010101010101ull), 8);
    EXPECT_EQ(qre::math::popcnt(UINT64_MAX), 64);
}

TEST(vecmath, ffs)
{
    // constexpr path
    static_assert(qre::math::ffs(0) == 0);
    static_assert(qre::math::ffs(1) == 1);
    static_assert(qre::math::ffs(2) == 2);
    static_assert(qre::math::ffs(3) == 1);
    static_assert(qre::math::ffs(0x8000000000000000ull) == 64);
    static_assert(qre::math::ffs(UINT64_MAX) == 1);

    // non-constexpr path
    EXPECT_EQ(qre::math::ffs(0), 0);
    EXPECT_EQ(qre::math::ffs(1), 1);
    EXPECT_EQ(qre::math::ffs(2), 2);
    EXPECT_EQ(qre::math::ffs(3), 1);
    EXPECT_EQ(qre::math::ffs(0x8000000000000000ull), 64);
    EXPECT_EQ(qre::math::ffs(UINT64_MAX), 1);
}

TEST(vecmath, fls)
{
    // constexpr path
    static_assert(qre::math::fls(0) == 0);
    static_assert(qre::math::fls(1) == 1);
    static_assert(qre::math::fls(2) == 2);
    static_assert(qre::math::fls(3) == 2);
    static_assert(qre::math::fls(0x8000000000000000ull) == 64);
    static_assert(qre::math::fls(UINT64_MAX) == 64);

    // non-constexpr path
    EXPECT_EQ(qre::math::fls(0), 0);
    EXPECT_EQ(qre::math::fls(1), 1);
    EXPECT_EQ(qre::math::fls(2), 2);
    EXPECT_EQ(qre::math::fls(3), 2);
    EXPECT_EQ(qre::math::fls(0x8000000000000000ull), 64);
    EXPECT_EQ(qre::math::fls(UINT64_MAX), 64);
}

TEST(vectmath, Vec2_AccessOperator)
{
    qre::math::Vec2f v = qre::math::Vec2f(1.0f, 2.0f);

    EXPECT_EQ(v[0], v.x);
    EXPECT_EQ(v[1], v.y);
}

TEST(vectmath, Vec3_AccessOperator)
{
    qre::math::Vec3f v = qre::math::Vec3f(1.0f, 2.0f, 3.0f);

    EXPECT_EQ(v[0], v.x);
    EXPECT_EQ(v[1], v.y);
    EXPECT_EQ(v[2], v.z);
}

TEST(vectmath, Vec4_AccessOperator)
{
    qre::math::Vec4f v = qre::math::Vec4f(1.0f, 2.0f, 3.0f, 4.0f);

    EXPECT_EQ(v[0], v.x);
    EXPECT_EQ(v[1], v.y);
    EXPECT_EQ(v[2], v.z);
    EXPECT_EQ(v[3], v.w);
}

TEST(vectmath, Quat_AccessOperator)
{
    qre::math::Quatf v = qre::math::Quatf(1.0f, 2.0f, 3.0f, 4.0f);

    EXPECT_EQ(v[0], v.x);
    EXPECT_EQ(v[1], v.y);
    EXPECT_EQ(v[2], v.z);
    EXPECT_EQ(v[3], v.w);
}

TEST(vectmath, Affine3_ExtractScaleRotationTranslation)
{
    qre::math::Point3f translation = qre::math::Point3f(1.0f, 2.0f, 3.0f);
    qre::math::Quatf rotationPositive = qre::math::Quatf(0.707106769f, 0.0f, 0.0f, 0.707106769f);
    qre::math::Quatf rotationNegative = qre::math::Quatf(0.707106769f, 0.0f, -0.707106769f, 0.0f);
    qre::math::Vec3f positiveScale = qre::math::Vec3f(1.5f, 2.5f, 3.5f);

    // Positive rotation case
    qre::math::Affine3f tranformation = qre::math::Affine3f::ScaleRotationTranslation(positiveScale, rotationPositive, translation);

    qre::math::Point3f extractedTranslation;
    qre::math::Quatf extractedRotation;
    qre::math::Vec3f extractedScale;

    tranformation.ExtractScaleRotationTranslation(&extractedScale, &extractedRotation, &extractedTranslation);

    EXPECT_EQ(extractedTranslation, translation);
    EXPECT_FLOAT_EQ(extractedRotation.x, rotationPositive.x);
    EXPECT_FLOAT_EQ(extractedRotation.y, rotationPositive.y);
    EXPECT_FLOAT_EQ(extractedRotation.z, rotationPositive.z);
    EXPECT_FLOAT_EQ(extractedRotation.w, rotationPositive.w);
    EXPECT_EQ(extractedScale, positiveScale);

    // Negative rotation case
    tranformation = qre::math::Affine3f::ScaleRotationTranslation(positiveScale, rotationNegative, translation);
    tranformation.ExtractScaleRotationTranslation(&extractedScale, &extractedRotation, &extractedTranslation);

    EXPECT_EQ(extractedTranslation, translation);
    EXPECT_FLOAT_EQ(extractedRotation.x, rotationNegative.x);
    EXPECT_FLOAT_EQ(extractedRotation.y, rotationNegative.y);
    EXPECT_FLOAT_EQ(extractedRotation.z, rotationNegative.z);
    EXPECT_FLOAT_EQ(extractedRotation.w, rotationNegative.w);
    EXPECT_EQ(extractedScale, positiveScale);
}

TEST(vecmath, aabb_distance)
{
    auto box = qre::math::Aabb3f::Unit();
    qre::math::Vec4f leftPlane(1.0f, 0.0f, 0.0f, 2.0f);
    qre::math::Vec4f rightPlane(-1.0f, 0.0f, 0.0f, 4.0f);
    qre::math::Vec4f centerPlane(1.0f, 0.0f, 0.0f, 0.0f);

    EXPECT_FLOAT_EQ(box.Distance(leftPlane), 1.0f);
    EXPECT_FLOAT_EQ(box.Distance(rightPlane), 3.0f);
    EXPECT_FLOAT_EQ(box.Distance(centerPlane), 0.0f);
    EXPECT_FLOAT_EQ(box.Distance(-leftPlane), -1.0f);
    EXPECT_FLOAT_EQ(box.Distance(-rightPlane), -3.0f);
    EXPECT_FLOAT_EQ(box.Distance(-centerPlane), -0.0f);
}

TEST(vecmath, Quat_Slerp)
{
    {
        SCOPED_TRACE("t = 0");
        float t = 0.0f;
        qre::math::Quatf a = { 0.0f, 0.0f, 0.0f, 0.0f };
        qre::math::Quatf b = { 0.0f, 0.0f, 0.0f, 1.0f };

        qre::math::Quatf result = qre::math::Quatf::Slerp(a, b, t);
        EXPECT_EQ(result, a);
    }

    {
        SCOPED_TRACE("t = 1");
        float t = 1.0f;
        qre::math::Quatf a = { 0.0f, 0.0f, 0.0f, 0.0f };
        qre::math::Quatf b = { 0.0f, 0.0f, 0.0f, 1.0f };

        qre::math::Quatf result = qre::math::Quatf::Slerp(a, b, t);
        EXPECT_EQ(result, b);
    }

    {
        SCOPED_TRACE("t = 0.2");
        float t = 0.2f;
        qre::math::Quatf a = { 0.0f, 0.0f, 0.0f, 0.0f };
        qre::math::Quatf b = { 0.0f, 0.0f, 0.0f, 1.0f };

        qre::math::Quatf result = qre::math::Quatf::Slerp(a, b, t);
        qre::math::Quatf expected = { 0.0f, 0.0f, 0.0f, 0.309017003f };
        EXPECT_EQ(result, expected);
    }

    {
        SCOPED_TRACE("Opposite handness");
        float t = 0.5f;

        qre::math::Quatf a = { 0.0f, 0.71f, 0.0f, 0.71f };
        qre::math::Quatf b = { 0.0f, -0.71f, 0.0f, 0.71f };

        qre::math::Quatf result = qre::math::Quatf::Slerp(a, b, t);

        qre::math::Quatf expected = { 0.0f, 0.0f, 0.0f, 1.00409162f };
        EXPECT_EQ(result, expected);
    }

    {
        SCOPED_TRACE("Angle == 0");
        float t = 0.5f;

        qre::math::Quatf a = { 0.0f, 0.0f, 1.0f, 1.0f };
        qre::math::Quatf b = { 0.0f, 0.0f, 1.0f, 0.0f };

        qre::math::Quatf result = qre::math::Quatf::Slerp(a, b, t);

        qre::math::Quatf expected = { 0.0f, 0.0f, 1.0f, 0.5f };
        EXPECT_EQ(result, expected);
    }
}
