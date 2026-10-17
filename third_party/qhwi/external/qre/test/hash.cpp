//
//  hash.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/math/hash.h>

TEST(Fnv1a32, c_string)
{
    constexpr uint32_t c_ExpectedHash = 3012568359;

    const char* helloWorld = "Hello World";

    uint32_t hash = qre::Fnv1a32(helloWorld);

    EXPECT_EQ(hash, c_ExpectedHash);
}

TEST(Fnv1a32, multiple_inputs)
{
    constexpr uint32_t c_ExpectedHash = 926844193;

    const char* hashInput1 = "Hello";
    const char* hashInput2 = "World";

    uint32_t hash = qre::Fnv1a32Init();
    qre::Fnv1a32Continue(hash, hashInput1);
    qre::Fnv1a32Continue(hash, hashInput2);

    EXPECT_EQ(hash, c_ExpectedHash);
}

TEST(Fnv1a64, c_string)
{
    constexpr uint64_t c_ExpectedHash = 4420528118743043111u;

    const char* helloWorld = "Hello World";

    uint64_t hash = qre::Fnv1a64(helloWorld);

    EXPECT_EQ(hash, c_ExpectedHash);
}

TEST(Fnv1a64, multiple_inputs)
{
    constexpr uint64_t c_ExpectedHash = 17863347649006167745u;

    const char* hashInput1 = "Hello";
    const char* hashInput2 = "World";

    uint64_t hash = qre::Fnv1a64Init();
    qre::Fnv1a64Continue(hash, hashInput1);
    qre::Fnv1a64Continue(hash, hashInput2);

    EXPECT_EQ(hash, c_ExpectedHash);
}
