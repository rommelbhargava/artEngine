//
//  os_android.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#include <qre/os/os.h>
#include <qre/os/threads.h>
#include <qre/memory/IntrusiveList.h>
#include <qre/memory/ObjectPool.h>
#include <qre/text/textutil.h>

#include <android/log.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace qre
{

// Keep a list of open file mappings so that files, mappings, and mapping views can be closed with
// just the pointer to the data.
struct FileMapping
{
    size_t length = 0;
    void* data = nullptr;
    void* base = nullptr;
    qre::IntrusiveList<FileMapping>::Node list;
};

static qre::FixedObjectPool<FileMapping, 16> s_fileMaps;
static qre::IntrusiveList<FileMapping> s_activeFileMaps;

Event::Event()
    : m_initialized(false)
    , m_signalled(false)
    , m_autoReset(false)
{
}

Event::~Event() {}

void Event::Init(bool autoReset /*= true*/, bool set /*= false*/)
{
    m_signalled = set;
    m_autoReset = autoReset;
    m_initialized = true;
}

void Event::Set()
{
    QRE_ASSERT(m_initialized);

    m_mutex.lock();
    m_signalled = true;
    m_mutex.unlock();
    m_cond.notify_one();
}

void Event::Reset()
{
    QRE_ASSERT(m_initialized);

    std::unique_lock lock(m_mutex);
    m_signalled = false;
}

void Event::Wait()
{
    QRE_ASSERT(m_initialized);

    std::unique_lock lock(m_mutex);
    m_cond.wait(lock, [this]() { return m_signalled; });
    if (m_autoReset)
    {
        m_signalled = false;
    }
}

bool Event::Poll()
{
    QRE_ASSERT(m_initialized);

    std::unique_lock lock(m_mutex);

    bool ret = m_signalled;
    if (ret && m_autoReset)
    {
        m_signalled = false;
    }

    return ret;
}

// Return a monotonically increasing timestamp in nanoseconds.
// CLOCK_MONOTONIC is used so the value is unaffected by wall-clock adjustments (NTP, DST, etc.).
uint64_t OsTimestamp()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return ts.tv_sec * 1'000'000'000ull + ts.tv_nsec;
}

double OsTimestampDeltaSeconds(uint64_t end, uint64_t begin)
{
    return OsTimestampDeltaNanoSeconds(end, begin) / 1e9;
}

// On Android, OsTimestamp() already returns nanoseconds, so the delta is a simple subtraction.
uint64_t OsTimestampDeltaNanoSeconds(uint64_t end, uint64_t begin)
{
    return end - begin;
}

// Write a formatted log message to the Android logcat and optionally a log file.
// Android's logcat has a per-message payload limit (~1 KB); long messages are split into chunks.
// The log file is opened lazily on the first message using double-checked locking.
void OsLogMessageV(LogChannel channel, LogSeverity severity, const char* format, va_list argList)
{
    static std::once_flag s_logFileOnce;
    static FILE* s_logFile = NULL;

    const int bufSize = vsnprintf(NULL, 0, format, argList);
    std::string buf;
    buf.resize(bufSize + 1);
    vsnprintf(buf.data(), bufSize + 1, format, argList);
    buf[bufSize] = '\0';

    // Map qre severity levels to Android log priorities.
    static constexpr android_LogPriority androidSeverity[] = {
        ANDROID_LOG_DEBUG,
        ANDROID_LOG_INFO,
        ANDROID_LOG_WARN,
        ANDROID_LOG_ERROR,
    };
    static_assert(std::size(androidSeverity) == LogSeverity_count, "Mismatch in androidSeverity size");

    // Android logcat truncates messages longer than MAX_PAYLOAD bytes; emit in chunks.
    static constexpr uint32_t MAX_PAYLOAD = 1023;
    uint32_t bytesLeft = bufSize;
    const char* bufPtr = buf.data();
    while (bytesLeft)
    {
        __android_log_print(androidSeverity[severity], g_LogChannelNames[channel], "%s", bufPtr);
        bytesLeft -= std::min(bytesLeft, MAX_PAYLOAD);
        if (bytesLeft == 0)
        {
            break;
        }
        bufPtr += MAX_PAYLOAD;
    }

    // Open the log file exactly once, even under concurrent calls.
    const char* logPath = OsGetLogFilePath();
    if (*logPath)
    {
        std::call_once(s_logFileOnce,
                       [&]
                       {
                           s_logFile = fopen(logPath, "wt");
                           if (!s_logFile)
                           {
                               __android_log_print(ANDROID_LOG_ERROR, g_LogChannelNames[qre::LogChannel_System], "Could not open log file %s for writing.", logPath);
                           }
                       });
    }

    if (s_logFile != nullptr)
    {
        fprintf(s_logFile, "%s[%s]: %s\n", g_LogChannelNames[channel], g_LogSeverityNames[severity], buf.c_str());
        fflush(s_logFile);
    }
}

// Returns true if targetFn exists and its mtime is >= that of controlFn.
// If controlFn does not exist, returns true (treat as up-to-date).
// If targetFn does not exist, returns false (needs to be rebuilt).
bool OsFileIsUpToDate(const char* targetFn, const char* controlFn)
{
    struct stat targetStat, controlStat;

    if (stat(controlFn, &controlStat) != 0)
    {
        // Control file missing — nothing to compare against, so treat as up-to-date.
        return true;
    }

    if (stat(targetFn, &targetStat) != 0)
    {
        return false; // Target does not exist; needs to be (re)built.
    }

    // difftime(a, b) returns a - b; >= 0 means target is at least as new as control.
    return difftime(targetStat.st_mtime, controlStat.st_mtime) >= 0;
}

void* OsFileMap(const char* fn, size_t* sizeOpt)
{
    int fd = open(fn, O_RDONLY);
    if (fd < 0)
    {
        return nullptr;
    }

    size_t fileSize = 0;
    void* mapping = OsFileMap(fd, 0, &fileSize);
    close(fd);

    if (sizeOpt)
    {
        *sizeOpt = fileSize;
    }
    return mapping;
}

// Map a section of an already-opened file descriptor into memory.
// mmap requires the offset to be page-aligned, so we round down and adjust the returned pointer.
// MAP_PRIVATE gives copy-on-write semantics; PROT_WRITE is needed for the COW page faults.
void* OsFileMap(int fd, size_t offset, size_t* sizeOpt)
{
    QRE_ASSERT(fd >= 0);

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
        struct stat s;
        fstat(fd, &s);
        length = s.st_size - offset;
    }
    else
    {
        length = *sizeOpt;
    }

    // mmap requires the offset to be a multiple of the page size.
    // Round down to the nearest page boundary and extend the mapped length accordingly.
    const size_t pageSize = sysconf(_SC_PAGE_SIZE);
    const off64_t alignedOffset = AlignDown(offset, pageSize);
    const size_t mappedLength = length + (offset - alignedOffset);

    void* const base = mmap64(NULL, mappedLength, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, alignedOffset);
    if (!base)
    {
        s_fileMaps.Free(newMap);
        return nullptr;
    }

    s_activeFileMaps.PushBack(&newMap->list);
    newMap->length = mappedLength;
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
            munmap(mapping->base, mapping->length);
            s_fileMaps.Free(mapping);
            return;
        }
    }

    QRE_ERROR_MSG("Un-mapping non-mapped file.");
}

bool OsGetExecutableDirectory(char* dst, size_t dstSize)
{
    if (dstSize >= 2)
    {
        dst[0] = '.';
        dst[1] = '\0';
    }

    // Always return false on Android since getting the executable directory is not supported.
    return false;
}

} //namespace qre
