//
//  os.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/os/os.h>

TEST(OS, OsPathGetDirectory)
{
#if QRE_PLATFORM_WINDOWS
    // Input and Expected Result
    std::vector<std::pair<const char*, const char*>> testParameters = {
        { "C:\\Test\\test.exe", "C:\\Test\\" },
        { "C:\\Test\\NestedDir\\test.exe", "C:\\Test\\NestedDir\\" },
        { "Test\\NestedDir\\test.exe", "Test\\NestedDir\\" },
        { "C:\\Test\\", "C:\\Test\\" },
        { "test.exe", "" },
    };
#else
    // Input and Expected Result
    std::vector<std::pair<const char*, const char*>> testParameters = {
        { "/Test/test.exe", "/Test/" },
        { "/Test/NestedDir/test", "/Test/NestedDir/" },
        { "Test/NestedDir/test.exe", "Test/NestedDir/" },
        { "/Test/", "/Test/" },
        { "test.exe", "" },
    };
#endif

    for (auto& inputAndResult : testParameters)
    {
        char buffer[1024];
        qre::OsPathGetDirectory(buffer, 1024, inputAndResult.first);
        ASSERT_STREQ(buffer, inputAndResult.second);
    }
}