//
//  threads.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/os/threads.h>

TEST(Threads, event_poll)
{
    bool first, second;

    qre::Event event;
    event.Init(false, true);

    first = event.Poll();
    EXPECT_TRUE(first);

    second = event.Poll();
    EXPECT_TRUE(second);

    // auto-reset event
    qre::Event eventAR;
    eventAR.Init(true, true);

    first = eventAR.Poll();
    EXPECT_TRUE(first);

    second = eventAR.Poll();
    EXPECT_FALSE(second);
}
