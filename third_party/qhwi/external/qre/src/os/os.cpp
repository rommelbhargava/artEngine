//
//  os.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#include <qre/os/os.h>
#include <qre/math/vecmath.h>
#include <qre/text/textutil.h>

#include <mutex>

#ifndef _MSC_VER
#    include <errno.h>

extern "C" int fopen_s(FILE** fp, const char* fn, const char* mode)
{
    QRE_ASSERT(fp != nullptr);
    QRE_ASSERT(fn != nullptr);
    QRE_ASSERT(mode != nullptr);

    if ((*fp = fopen(fn, mode)) == nullptr)
    {
        return errno;
    }

    return 0;
}
#endif //_MSC_VER

namespace qre
{

static char s_logFilePath[256] = "qreLog.txt";
static char s_internalDataFilesPath[256] = ".";
static bool s_logConsole = false;

static std::mutex s_pipeMutex;

static DbgAssertHandler s_assertHandler = nullptr;

int GetFormattedLengthV(const char* format, va_list argList)
{
    const int size = vsnprintf(nullptr, 0, format, argList);
    return size;
}

int GetFormattedLength(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const int size = GetFormattedLengthV(format, args);
    va_end(args);
    return size;
}

void DbgSetAssertHandler(DbgAssertHandler handler)
{
    s_assertHandler = handler;
}

#if QRE_ENABLE_ASSERT
// Implementation note: route all default assert output through OsLogMessage so assert reporting
// stays consistent with the rest of the platform logging pipeline.
static void defaultAssertHandler(const char* condition, const char* location, const char* message)
{
    if (condition && *condition)
    {
        OsLogMessage(LogChannel_System, LogSeverity_Debug, "%s: %s (%s)", location, message, condition);
    }
    else
    {
        OsLogMessage(LogChannel_System, LogSeverity_Debug, "%s: %s", location, message);
    }
}

void DbgOnAssert(const char* condition, const char* location, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    char message[4096];
    VPrintfSafe(message, fmt, args);

    if (!s_assertHandler || s_assertHandler(location, condition, message))
    {
        defaultAssertHandler(condition, location, message);
    }

    va_end(args);
}
#endif

// Split a mutable command-line string into tokens in-place.
// Tokens are separated by spaces/tabs. Quoted tokens (single or double quotes) may contain
// embedded whitespace; the opening quote character is consumed and the closing quote is replaced
// with a NUL terminator. The returned argv array points into cmdLine and is valid as long as
// cmdLine is not freed or modified.
// NOTE: argv_ is a static buffer — this function is NOT re-entrant.
int OsSplitCommandLine(char* cmdLine, char*** argv)
{
    int argc = 0;
    static char* argv_[1024];
    QRE_ASSERT_MSG(cmdLine && argv, "cmdLine != argv");

    // Skip leading whitespace.
    while (*cmdLine && (*cmdLine == ' ' || *cmdLine == '\t'))
    {
        ++cmdLine;
    }

    while (*cmdLine)
    {
        QRE_ASSERT_MSG(argc < int(std::size(argv_)), "argc less than size(argv).");

        if (*cmdLine == '\'' || *cmdLine == '"')
        {
            // Quoted argument: consume the opening quote, record the start, then scan
            // forward until the matching closing quote (nesting is not supported).
            const char match = *cmdLine++;
            argv_[argc++] = cmdLine;
            while (*cmdLine && *cmdLine != match)
            {
                ++cmdLine;
            }
        }
        else
        {
            // Unquoted argument: record the start and scan to the next whitespace.
            argv_[argc++] = cmdLine;
            while (*cmdLine && (*cmdLine != ' ' && *cmdLine != '\t'))
            {
                ++cmdLine;
            }
        }

        // NUL-terminate the current token and skip trailing whitespace.
        if (*cmdLine)
        {
            *cmdLine++ = '\0';
            while (*cmdLine && (*cmdLine == ' ' || *cmdLine == '\t'))
            {
                ++cmdLine;
            }
        }
    }

    argv_[argc] = nullptr; // Sentinel required by POSIX argv convention.

    *argv = argv_;
    return argc;
}

void OsSetLogFilePath(const char* path)
{
    StrCpySafe(s_logFilePath, path ? path : "");
}

const char* OsGetLogFilePath()
{
    return s_logFilePath;
}

void OsSetInternalDataPath(const char* path)
{
    StrCpySafe(s_internalDataFilesPath, path);
}

const char* OsGetInternalDataPath()
{
    return s_internalDataFilesPath;
}

void OsSetLogConsole(bool logConsole)
{
    s_logConsole = logConsole;
}

bool OsGetLogConsole()
{
    return s_logConsole;
}

// Return a pointer to the filename component of srcPath (the part after the last '/' or '\').
// If no separator is found, returns srcPath itself.
const char* OsPathGetFilename(const char* srcPath)
{
    QRE_ASSERT(srcPath != nullptr);

    // Track the last directory separator seen; dirEnd+1 is the filename start.
    const char* dirEnd = nullptr;
    for (const char* s = srcPath; *s; ++s)
    {
        if (*s == '/')
        {
            dirEnd = s;
        }
#if QRE_PLATFORM_WINDOWS
        else if (*s == '\\')
        {
            dirEnd = s;
        }
#endif
    }

    return dirEnd ? dirEnd + 1 : srcPath;
}

// Return a pointer to the file extension of srcPath (the last '.' in the filename, dot included).
// Leading dots in the filename (e.g. ".hidden") are not treated as extensions.
// Returns a pointer to the NUL terminator if no extension is found.
const char* OsPathGetExtension(const char* srcPath)
{
    QRE_ASSERT(srcPath != nullptr);

    const char* fn = OsPathGetFilename(srcPath);

    // Skip leading dots so ".hidden" is not treated as having an empty stem.
    while (*fn == '.')
    {
        ++fn;
    }

    // Scan for the last dot in the remaining filename.
    const char* ext = nullptr;
    for (; *fn; ++fn)
    {
        if (*fn == '.')
        {
            ext = fn;
        }
    }

    // fn now points to the NUL terminator; return it when no extension was found.
    return ext ? ext : fn;
}

bool OsPathGetDirectory(char* dst, size_t dstSize, const char* srcPath)
{
    QRE_ASSERT(dst != nullptr || dstSize == 0);
    QRE_ASSERT(srcPath != nullptr);

    return PrintfSafe(dst, dstSize, "%.*s", int(OsPathGetFilename(srcPath) - srcPath), srcPath);
}

bool OsPathGetBaseName(char* dst, size_t dstSize, const char* srcPath)
{
    QRE_ASSERT(dst != nullptr || dstSize == 0);
    QRE_ASSERT(srcPath != nullptr);

    const char* fn = OsPathGetFilename(srcPath);
    return PrintfSafe(dst, dstSize, "%.*s", int(OsPathGetExtension(fn) - fn), fn);
}

FILE* OsPipeOpen(const char* command, const char* mode)
{
    QRE_ASSERT(command != nullptr);
    QRE_ASSERT(mode != nullptr);

    std::lock_guard<std::mutex> guard(s_pipeMutex);
#if _MSC_VER
    return _popen(command, mode);
#else
    return popen(command, mode);
#endif
}

int OsPipeClose(FILE* stream)
{
    QRE_ASSERT(stream != nullptr);

    std::lock_guard<std::mutex> guard(s_pipeMutex);
#if _MSC_VER
    return _pclose(stream);
#else
    return pclose(stream);
#endif
}

} // namespace qre
