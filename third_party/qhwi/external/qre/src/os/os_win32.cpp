//
//  os_win32.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#include <qre/os/os.h>
#include <qre/os/threads.h>
#include <qre/math/vecmath.h>
#include <qre/memory/IntrusiveList.h>
#include <qre/memory/ObjectPool.h>
#include <qre/text/textutil.h>
#include <share.h>

namespace qre
{

// Keep a list of open file mappings so that files, mappings, and mapping views can be closed with
// just the pointer to the data.
struct FileMapping
{
    HANDLE fileMapping = NULL;
    void* data = nullptr;
    void* base = nullptr;
    qre::IntrusiveList<FileMapping>::Node list;
};

static qre::FixedObjectPool<FileMapping, 16> s_fileMaps;
static qre::IntrusiveList<FileMapping> s_activeFileMaps;

// RAII class that will allocate / attach a console and free it once it is no longer used
class ConsoleHandle
{
public:
    ConsoleHandle()
    {
        // If called from a console window then print to that console window
        m_consoleAttached = AttachConsole(ATTACH_PARENT_PROCESS);

        if (!m_consoleAttached)
        {
            if (GetLastError() == ERROR_ACCESS_DENIED) // ERROR_ACCESS_DENIED indicates we are already attached to a console
            {
                m_consoleAttached = true;
            }
            else // Otherwise create a new console window
            {
                m_consoleAttached = AllocConsole();
            }
        }
    }

    ~ConsoleHandle() { FreeConsole(); }

    ConsoleHandle(ConsoleHandle&& other) = delete;
    ConsoleHandle(const ConsoleHandle& other) = delete;

    ConsoleHandle& operator=(ConsoleHandle&& other) = delete;
    ConsoleHandle& operator=(const ConsoleHandle& other) = delete;

    bool IsConsoleAttached() const { return m_consoleAttached; }

private:
    bool m_consoleAttached = false;
};

static std::unique_ptr<ConsoleHandle> s_ConsoleHandle = nullptr;

Event::Event()
    : m_event(NULL)
{
}

Event::~Event()
{
    if (m_event)
    {
        QRE_VERIFY(CloseHandle(m_event));
    }
}

void Event::Init(bool autoReset /*= true*/, bool set /*= false*/)
{
    QRE_ASSERT_MSG(m_event == NULL, "Double-initializing Event.");
    m_event = CreateEventA(NULL, !autoReset, set, NULL);
    QRE_ASSERT_MSG(m_event != NULL, "Failed to create event.");
}

void Event::Set()
{
    QRE_ASSERT(m_event != NULL);
    SetEvent(m_event);
}

void Event::Reset()
{
    QRE_ASSERT(m_event != NULL);
    ResetEvent(m_event);
}

void Event::Wait()
{
    QRE_ASSERT(m_event != NULL);
    QRE_VERIFY(WaitForSingleObject(m_event, INFINITE) == WAIT_OBJECT_0);
}

bool Event::Poll()
{
    QRE_ASSERT(m_event != NULL);
    return WaitForSingleObject(m_event, 0) == WAIT_OBJECT_0;
}

uint64_t OsTimestamp()
{
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return li.QuadPart;
}

uint64_t OsGetPerformanceFrequency()
{
    static uint64_t s_freq;
    if (s_freq == 0)
    {
        // QPC frequency is fixed at boot time, so lazy initialisation is safe without a lock.
        LARGE_INTEGER li;
        QueryPerformanceFrequency(&li);
        s_freq = uint64_t(li.QuadPart);
        QRE_ASSERT(s_freq != 0.0f);
    }
    return s_freq;
}

uint64_t OsTimestampDeltaNanoSeconds(uint64_t end, uint64_t begin)
{
    const uint64_t freq = OsGetPerformanceFrequency();
    // Scale the tick delta to nanoseconds. Intermediate multiplication uses double to avoid
    // overflow for large deltas before dividing by the frequency.
    return static_cast<uint64_t>((static_cast<double>(end - begin) * 1e9) / static_cast<double>(freq));
}

double OsTimestampDeltaSeconds(uint64_t end, uint64_t begin)
{
    return OsTimestampDeltaNanoSeconds(end, begin) / 1e9;
}

// Write a formatted log message to the debug output, log file, stdout, and optionally the console.
// The log file is opened lazily on the first message using double-checked locking.
void OsLogMessageV(LogChannel channel, LogSeverity severity, const char* format, va_list argList)
{
    static std::once_flag s_logFileOnce;
    static FILE* s_logFile = NULL;

    QRE_ASSERT(format != nullptr);

    // +2: one byte for '\n', one for the NUL terminator.
    const int bufSize = GetFormattedLengthV(format, argList) + 2;
    if (bufSize < 0)
    {
        OutputDebugStringA("Error formatting string for output.");
        return;
    }

    char* buf = new char[bufSize];
    {
        VPrintfSafe(buf, bufSize, format, argList);
        buf[bufSize - 2] = '\n';
        buf[bufSize - 1] = '\0';
    }

    OutputDebugStringA(buf);

    // Open the log file exactly once, even under concurrent calls.
    const char* logPath = OsGetLogFilePath();
    if (*logPath)
    {
        std::call_once(s_logFileOnce,
                       [&]
                       {
                           s_logFile = _fsopen(logPath, "wt", _SH_DENYWR);
                           if (!s_logFile)
                           {
                               OutputDebugStringA("Could not open log file for writing.");
                           }
                       });
    }

    if (s_logFile != nullptr)
    {
        fprintf_s(s_logFile, "%s[%s]: %s", g_LogChannelNames[channel], g_LogSeverityNames[severity], buf);
        fflush(s_logFile);
    }

    // log data to console as well.
    fprintf_s(stdout, "%s[%s]: %s", g_LogChannelNames[channel], g_LogSeverityNames[severity], buf);

    if (OsGetLogConsole())
    {
        if (!s_ConsoleHandle)
        {
            s_ConsoleHandle = std::make_unique<ConsoleHandle>();

            if (!s_ConsoleHandle->IsConsoleAttached())
            {
                // Disable console logging as no console is available
                OsSetLogConsole(false);
                OsLogMessage(LogChannel_System, LogSeverity_Error, "Console logging not available!");
            }
        }

        if (s_ConsoleHandle && s_ConsoleHandle->IsConsoleAttached())
        {
            HANDLE stdHandle = severity == LogSeverity_Error ? GetStdHandle(STD_ERROR_HANDLE) : GetStdHandle(STD_OUTPUT_HANDLE);
            if (stdHandle != NULL && stdHandle != INVALID_HANDLE_VALUE)
            {
                int consoleSize = GetFormattedLength("%s[%s]: %s", g_LogChannelNames[channel], g_LogSeverityNames[severity], buf) + 1;
                char* consoleMessage = new char[consoleSize];
                PrintfSafe(consoleMessage, consoleSize, "%s[%s]: %s", g_LogChannelNames[channel], g_LogSeverityNames[severity], buf);
                DWORD charactersWritten = 0;
                WriteConsoleA(stdHandle, consoleMessage, (DWORD)strnlen_s(consoleMessage, consoleSize), &charactersWritten, NULL);
                delete[] consoleMessage;
            }
        }
    }

    delete[] buf;
}

// Returns true if targetFn exists and its last-write time is >= that of controlFn.
// If controlFn does not exist, returns true (treat as up-to-date).
// If targetFn does not exist, returns false (needs to be rebuilt).
bool OsFileIsUpToDate(const char* targetFn, const char* controlFn)
{
    const HANDLE controlFile = CreateFile(controlFn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (controlFile == INVALID_HANDLE_VALUE)
    {
        // Control file missing — nothing to compare against, so treat as up-to-date.
        return true;
    }

    const HANDLE targetFile = CreateFile(targetFn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (targetFile == INVALID_HANDLE_VALUE)
    {
        CloseHandle(controlFile);
        return false; // Target does not exist; needs to be (re)built.
    }

    FILETIME controlTime;
    GetFileTime(controlFile, NULL, NULL, &controlTime);
    CloseHandle(controlFile);

    FILETIME targetTime;
    GetFileTime(targetFile, NULL, NULL, &targetTime);
    CloseHandle(targetFile);

    // CompareFileTime returns <=0 when controlTime <= targetTime, i.e. target is at least as new.
    return CompareFileTime(&controlTime, &targetTime) <= 0;
}

void* OsFileMap(const char* fn, size_t* sizeOpt)
{
    HANDLE fileHandle = CreateFileA(fn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (fileHandle == INVALID_HANDLE_VALUE)
    {
        return nullptr;
    }

    size_t fileSize = 0;
    void* mapping = OsFileMap(fileHandle, 0, &fileSize);
    CloseHandle(fileHandle);

    if (sizeOpt)
    {
        *sizeOpt = fileSize;
    }
    return mapping;
}

// Map a section of an already-opened file handle into memory.
// MapViewOfFile requires the offset to be aligned to the system allocation granularity,
// so we round offset down and adjust the returned pointer accordingly.
void* OsFileMap(HANDLE fileHandle, size_t offset, size_t* sizeOpt)
{
    QRE_ASSERT(fileHandle != INVALID_HANDLE_VALUE);

    FileMapping* newMap = s_fileMaps.Alloc();
    if (!newMap)
    {
        return nullptr;
    }

    // Determine the number of bytes to map.
    size_t length;
    if (!sizeOpt || *sizeOpt == 0)
    {
        // Map to end of file.
        LARGE_INTEGER fileSize;
        QRE_VERIFY(GetFileSizeEx(fileHandle, &fileSize));
        length = fileSize.QuadPart - offset;
    }
    else
    {
        length = *sizeOpt;
    }

    const HANDLE fileMapping = CreateFileMappingA(fileHandle, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!fileMapping)
    {
        s_fileMaps.Free(newMap);
        return nullptr;
    }

    // MapViewOfFile requires the offset to be a multiple of dwAllocationGranularity.
    // Round down to the nearest granularity boundary and extend the mapped length accordingly.
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    const size_t alignedOffset = AlignDown(offset, sysInfo.dwAllocationGranularity);
    const size_t mappedLength = length + (offset - alignedOffset);

    void* const base = MapViewOfFile(fileMapping, FILE_MAP_READ | FILE_MAP_COPY, (DWORD)(alignedOffset >> 32), (DWORD)alignedOffset, mappedLength);
    if (!base)
    {
        CloseHandle(fileMapping);
        s_fileMaps.Free(newMap);
        return nullptr;
    }

    s_activeFileMaps.PushBack(&newMap->list);
    newMap->fileMapping = fileMapping;
    newMap->base = base;
    newMap->data = static_cast<char*>(base) + (offset - alignedOffset);

    if (sizeOpt)
    {
        *sizeOpt = length;
    }
    return newMap->data;
}

void OsFileUnmap(void* data)
{
    if (!data)
    {
        return;
    }

    for (auto i = s_activeFileMaps.Begin(); i != s_activeFileMaps.End(); i = i->Next())
    {
        FileMapping* mapping = QRE_INTRUSIVE_LIST_NODE_OWNER(i, list);
        if (mapping->data == data)
        {
            UnmapViewOfFile(mapping->base);
            CloseHandle(mapping->fileMapping);
            s_fileMaps.Free(mapping);
            return;
        }
    }

    QRE_ERROR_MSG("Un-mapping non-mapped file.");
}

bool OsGetExecutableDirectory(char* dst, size_t dstSize)
{
    DWORD bufferSize = static_cast<DWORD>(dstSize);
    DWORD result = GetModuleFileNameA(NULL, dst, bufferSize);
    if (result == 0)
    {
        return false;
    }

    return OsPathGetDirectory(dst, dstSize, dst);
}

} //namespace qre
