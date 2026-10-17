//
//  StaticVector.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/memory/StaticVector.h>
#include <qre/memory/StaticQueue.h>

#include <algorithm>

TEST(StaticVector, comparison)
{
    qre::StaticVector<int, 3> a = { 1, 2, 3 };
    qre::StaticVector<int, 4> b = { 4, 5, 6, 7 };
    qre::StaticVector<int, 3> c = { 1, 2, 3, 4 };

    EXPECT_EQ(a == a, true);
    EXPECT_EQ(a != a, false);
    EXPECT_EQ(a < a, false);
    EXPECT_EQ(a <= a, true);
    EXPECT_EQ(a > a, false);
    EXPECT_EQ(a >= a, true);

    EXPECT_EQ(a == b, false);
    EXPECT_EQ(a != b, true);
    EXPECT_EQ(a < b, true);
    EXPECT_EQ(a <= b, true);
    EXPECT_EQ(a > b, false);
    EXPECT_EQ(a >= b, false);

    EXPECT_EQ(a == c, false);
    EXPECT_EQ(a != c, true);
    EXPECT_EQ(a < c, true);
    EXPECT_EQ(a <= c, true);
    EXPECT_EQ(a > c, false);
    EXPECT_EQ(a >= c, false);
}

TEST(StaticQueue, random_access)
{
    qre::StaticQueue<int, 15> a = { 3, 6, 10, 14, 1, 0, 2, 7, 9, 12, 8, 4, 5, 11, 13 };

    std::sort(a.begin(), a.end());

    for (size_t i = 0; i < a.size(); ++i)
    {
        EXPECT_EQ(a[i], int(i));
    }
}
