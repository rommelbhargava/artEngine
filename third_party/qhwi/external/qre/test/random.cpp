//
//  random.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/math/random.h>

#include <random>

// Verify that Random32 is compatible with std::uniform_x_distribution
TEST(Random32, std_uniform_x_distribution)
{
    qre::math::Random32 random;

    std::uniform_real_distribution realDist(1.0, 2.0);
    double randomDouble = realDist(random);
    EXPECT_TRUE(randomDouble == randomDouble);

    std::uniform_int_distribution intDist(1, 2);
    int randomInt = intDist(random);
    EXPECT_TRUE(randomInt == randomInt);

    SUCCEED();
}

// Verify that Random64 is compatible with std::uniform_x_distribution
TEST(Random64, std_uniform_x_distribution)
{
    qre::math::Random64 random;

    std::uniform_real_distribution realDist(1.0, 2.0);
    double randomDouble = realDist(random);
    EXPECT_TRUE(randomDouble == randomDouble);

    std::uniform_int_distribution intDist(1, 2);
    int randomInt = intDist(random);
    EXPECT_TRUE(randomInt == randomInt);

    SUCCEED();
}