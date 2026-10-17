//
//  logging.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/os/os.h>

#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#    include <windows.h>
#endif

namespace
{

// Use the Windows API directly with maximum sharing so we can read the file
// while the log FILE* still holds it open for writing. The CRT _fsopen wrapper
// still hits a sharing violation when the existing write handle was opened with
// restrictive sharing; CreateFile with FILE_SHARE_READ|WRITE|DELETE bypasses this.
// Use CreateFile with maximum sharing so the file can be read while the log
// FILE* still holds it open. On POSIX, fopen does not have this restriction.
std::string GetFileContent(const char* path)
{
#ifdef _WIN32
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        return {};
    }
    LARGE_INTEGER size = {};
    if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0)
    {
        CloseHandle(h);
        return {};
    }
    std::string content(static_cast<size_t>(size.QuadPart), '\0');
    DWORD bytesRead = 0;
    ::ReadFile(h, &content[0], static_cast<DWORD>(content.size()), &bytesRead, NULL);
    CloseHandle(h);
    content.resize(bytesRead);
    return content;
#else
    FILE* f = fopen(path, "rb");
    if (!f)
    {
        return {};
    }
    fseek(f, 0, SEEK_END);
    const long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0)
    {
        fclose(f);
        return {};
    }
    std::string content(static_cast<size_t>(len), '\0');
    const size_t bytesRead = fread(&content[0], 1, static_cast<size_t>(len), f);
    fclose(f);
    content.resize(bytesRead);
    return content;
#endif
}

} // namespace

// -- API ----------------------------------------------------------------------

TEST(Logging, SetAndGetFilePath)
{
    // Snapshot current path so we can restore it after this test.
    const std::string original(qre::OsGetLogFilePath());

    qre::OsSetLogFilePath("custom_path.log");
    EXPECT_STREQ(qre::OsGetLogFilePath(), "custom_path.log");

    qre::OsSetLogFilePath(nullptr);
    EXPECT_STREQ(qre::OsGetLogFilePath(), "");

    qre::OsSetLogFilePath(original.empty() ? nullptr : original.c_str());
}

// -- File content -------------------------------------------------------------
//
// OsLogMessageV opens the log file the first time a message is sent while a
// non-empty path is configured. gtest_discover_tests runs each test in its own
// process (PRE_TEST mode), so each test starts with a fresh once_flag. Setting
// the path before the first OsLogMessage call controls which file is opened.
// Each test uses a distinct file name to avoid conflicts when tests run in
// parallel across processes.

TEST(Logging, MessageAppearsInFile)
{
    const char* testFile = "qre_log_MessageAppearsInFile.log";
    std::remove(testFile);
    qre::OsSetLogFilePath(testFile);

    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Info, "LOGGING_TEST_MARKER_MessageAppearsInFile");

    EXPECT_NE(GetFileContent(testFile).find("LOGGING_TEST_MARKER_MessageAppearsInFile"), std::string::npos);
    std::remove(testFile);
}

TEST(Logging, AllSeverityLevelsReachFile)
{
    const char* testFile = "qre_log_AllSeverityLevels.log";
    std::remove(testFile);
    qre::OsSetLogFilePath(testFile);

    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Debug, "SEV_DBG_MARKER");
    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Info, "SEV_INF_MARKER");
    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Warning, "SEV_WRN_MARKER");
    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Error, "SEV_ERR_MARKER");

    const std::string contents = GetFileContent(testFile);
    EXPECT_NE(contents.find("SEV_DBG_MARKER"), std::string::npos);
    EXPECT_NE(contents.find("SEV_INF_MARKER"), std::string::npos);
    EXPECT_NE(contents.find("SEV_WRN_MARKER"), std::string::npos);
    EXPECT_NE(contents.find("SEV_ERR_MARKER"), std::string::npos);
    std::remove(testFile);
}

TEST(Logging, OutputLineContainsChannelAndSeverityLabels)
{
    // Verifies the format is "Channel[Severity]: message" by checking that the
    // line containing our marker also has '[', ']', and ':' before the message.
    const char* testFile = "qre_log_FormatCheck.log";
    std::remove(testFile);
    qre::OsSetLogFilePath(testFile);

    const char* marker = "FORMAT_CHECK_MARKER_OutputLineContainsChannelAndSeverityLabels";
    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Warning, marker);

    const std::string contents = GetFileContent(testFile);
    const auto markerPos = contents.find(marker);
    ASSERT_NE(markerPos, std::string::npos) << "Marker not found in log file.";

    // Extract the line containing the marker.
    const auto lineStart = contents.rfind('\n', markerPos > 0 ? markerPos - 1 : 0);
    const auto lineEnd = contents.find('\n', markerPos);
    const std::string line = contents.substr(lineStart == std::string::npos ? 0 : lineStart + 1,
                                             lineEnd == std::string::npos ? std::string::npos : lineEnd - (lineStart == std::string::npos ? 0 : lineStart + 1));

    EXPECT_NE(line.find('['), std::string::npos) << "Missing '[' in: " << line;
    EXPECT_NE(line.find(']'), std::string::npos) << "Missing ']' in: " << line;
    EXPECT_NE(line.find(':'), std::string::npos) << "Missing ':' in: " << line;
    std::remove(testFile);
}

// -- Thread safety ------------------------------------------------------------

TEST(Logging, ConcurrentWritesDoNotCrash)
{
    const char* testFile = "qre_log_ConcurrentWrites.log";
    std::remove(testFile);
    qre::OsSetLogFilePath(testFile);

    constexpr int kThreads = 8;
    constexpr int kMessages = 100;

    std::vector<std::thread> threads;
    threads.reserve(kThreads);

    for (int t = 0; t < kThreads; ++t)
    {
        threads.emplace_back(
            [t]
            {
                for (int m = 0; m < kMessages; ++m)
                {
                    qre::OsLogMessage(qre::LogChannel_System, qre::LogSeverity_Info, "ConcurrentWrites thread=%d msg=%d", t, m);
                }
            });
    }

    for (auto& th : threads)
    {
        th.join();
    }

    SUCCEED(); // reaching here without crash or assertion failure is the test
    std::remove(testFile);
}
