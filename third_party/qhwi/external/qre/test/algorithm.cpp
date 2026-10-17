//
//  algorithm.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/algorithm.h>
#include <iterator>

TEST(algorithm, binary_search)
{
    std::vector<int> va = {};
    std::vector<int> vb = { 0 };
    std::vector<int> vc = { 0, 1 };
    std::vector<int> vd = { 0, 1, 2 };
    std::vector<int> ve = { 0, 1, 2, 3 };
    std::vector<int> vf = { 0, 1, 2, 3, 4 };

    EXPECT_EQ(qre::binary_search(std::begin(va), std::end(va), 3), std::end(va));
    EXPECT_EQ(qre::binary_search(std::begin(vb), std::end(vb), 3), std::end(vb));
    EXPECT_EQ(qre::binary_search(std::begin(vc), std::end(vc), 3), std::end(vc));
    EXPECT_EQ(qre::binary_search(std::begin(vd), std::end(vd), 3), std::end(vd));
    EXPECT_EQ(qre::binary_search(std::begin(ve), std::end(ve), 3), std::begin(ve) + 3);
    EXPECT_EQ(qre::binary_search(std::begin(vf), std::end(vf), 3), std::begin(vf) + 3);

    int ab[] = { 0 };
    int ac[] = { 0, 1 };
    int ad[] = { 0, 1, 2 };
    int ae[] = { 0, 1, 2, 3 };
    int af[] = { 0, 1, 2, 3, 4 };

    EXPECT_EQ(qre::binary_search(std::begin(ab), std::end(ab), 3), std::end(ab));
    EXPECT_EQ(qre::binary_search(std::begin(ac), std::end(ac), 3), std::end(ac));
    EXPECT_EQ(qre::binary_search(std::begin(ad), std::end(ad), 3), std::end(ad));
    EXPECT_EQ(qre::binary_search(std::begin(ae), std::end(ae), 3), std::begin(ae) + 3);
    EXPECT_EQ(qre::binary_search(std::begin(af), std::end(af), 3), std::begin(af) + 3);
}
