//
//  os.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#ifndef QRE_OS_H
#define QRE_OS_H

#include <qre/common.h>

#ifdef _WIN32
#    define WIN32_LEAN_AND_MEAN
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    define NOCRYPT
#    include <Windows.h>
#    undef near
#    undef far
#    undef NEAR
#    undef FAR
#    define NEAR
#    define FAR
#elif defined(__ANDROID__)
#    include <android/native_window.h>
#endif
#include <cstdarg>
#include <span>
#include <stdio.h>
#include <utility>

#if QRE_PLATFORM_WINDOWS
#    define QRE_MAX_PATH 260
#elif QRE_PLATFORM_ANDROID
#    define QRE_MAX_PATH 256
#else
#    define QRE_MAX_PATH 1024
#endif

namespace qre
{

/**
 * @brief Identifies the subsystem that produced a log message.
 */
enum LogChannel
{
    LogChannel_Unknown,  ///< Unclassified / catch-all channel.
    LogChannel_System,   ///< OS, file I/O, and platform services.
    LogChannel_Graphics, ///< Rendering and GPU-related messages.
    LogChannel_Physics,  ///< Physics simulation messages.
    LogChannel_Convert,  ///< Asset conversion / pipeline messages.

    LogChannel_count
};

/**
 * @brief Severity level of a log message, in increasing order of importance.
 */
enum LogSeverity
{
    LogSeverity_Debug,   ///< Verbose diagnostic output; typically disabled in release builds.
    LogSeverity_Info,    ///< Informational messages about normal operation.
    LogSeverity_Warning, ///< Unexpected but recoverable conditions.
    LogSeverity_Error,   ///< Errors that may affect correctness or stability.

    LogSeverity_count
};

constexpr const char* g_LogChannelNames[] = { "Unknown", "System", "Graphics", "Physics", "Convert" };
static_assert(std::size(g_LogChannelNames) == LogChannel_count, "Incorrect g_LogChannelNames size.");

constexpr const char* g_LogSeverityNames[] = { "Debug", "Info", "Warning", "Error" };
static_assert(std::size(g_LogSeverityNames) == LogSeverity_count, "Incorrect g_LogSeverityNames size.");

/**
 * @brief Returns the current time as a platform-specific tick count.
 *
 * Use `OsTimestampDeltaSeconds()` or `OsTimestampDeltaNanoSeconds()` to convert the
 * difference between two timestamps into a human-readable duration.
 *
 * @return Monotonically increasing tick value. The unit is platform-dependent.
 */
uint64_t OsTimestamp();

/**
 * @brief Converts the difference between two timestamps to seconds.
 *
 * @param end   Timestamp recorded after the interval.
 * @param begin Timestamp recorded before the interval.
 * @return Elapsed time in seconds.
 */
double OsTimestampDeltaSeconds(uint64_t end, uint64_t begin);

/**
 * @brief Converts the difference between two timestamps to nanoseconds.
 *
 * @param end   Timestamp recorded after the interval.
 * @param begin Timestamp recorded before the interval.
 * @return Elapsed time in nanoseconds.
 */
uint64_t OsTimestampDeltaNanoSeconds(uint64_t end, uint64_t begin);

/**
 * @brief Returns the number of characters that `vprintf(format, argList)` would produce.
 *
 * @param format  `printf`-style format string.
 * @param argList Argument list matching the format string.
 * @return Character count, not including the null terminator. Returns a negative value on error.
 */
int GetFormattedLengthV(const char* format, va_list argList);

/**
 * @brief Returns the number of characters that `printf(format, ...)` would produce.
 *
 * @param format `printf`-style format string.
 * @param ...    Arguments matching the format string.
 * @return Character count, not including the null terminator. Returns a negative value on error.
 */
int GetFormattedLength(const char* format, ...);

/**
 * @brief Emits a formatted log message to the configured log destinations.
 *
 * Writes to the log file (if set via `OsSetLogFilePath()`) and/or the console
 * (if enabled via `OsSetLogConsole()`). On Android, writes to logcat.
 *
 * @param channel  Subsystem that produced the message.
 * @param severity Severity level of the message.
 * @param format   `printf`-style format string.
 * @param argList  Argument list matching the format string.
 */
void OsLogMessageV(LogChannel channel, LogSeverity severity, const char* format, va_list argList);

/**
 * @brief Sets the path of the log file.
 *
 * If `path` is non-null, log messages are appended to the specified file.
 * Pass `nullptr` to disable file logging.
 *
 * @param path Path to the log file, or `nullptr` to disable.
 */
void OsSetLogFilePath(const char* path);

/**
 * @brief Returns the currently configured log file path.
 *
 * @return Path string set by `OsSetLogFilePath()`, or `nullptr` if file logging is disabled.
 */
const char* OsGetLogFilePath();

/**
 * @brief Enables or disables logging to the system console (stdout/stderr).
 *
 * @param logConsole `true` to enable console output; `false` to disable.
 */
void OsSetLogConsole(bool logConsole);

/**
 * @brief Returns whether console logging is currently enabled.
 *
 * @return `true` if console logging is enabled.
 */
bool OsGetLogConsole();

/**
 * @brief Sets the platform-specific internal data path used for writable storage.
 *
 * On Android, this is typically the app's internal storage directory.
 *
 * @param path Null-terminated path string.
 */
void OsSetInternalDataPath(const char* path);

/**
 * @brief Returns the currently configured internal data path.
 *
 * @return Path string set by `OsSetInternalDataPath()`, or `nullptr` if not set.
 */
const char* OsGetInternalDataPath();

/**
 * @brief Emits a formatted log message (variadic convenience wrapper).
 *
 * @param channel  Subsystem that produced the message.
 * @param severity Severity level of the message.
 * @param format   `printf`-style format string.
 * @param ...      Arguments matching the format string.
 */
inline void OsLogMessage(LogChannel channel, LogSeverity severity, char const* format, ...)
{
    va_list argList;
    va_start(argList, format);

    OsLogMessageV(channel, severity, format, argList);

    va_end(argList);
}

/**
 * @brief Splits a single command-line string into an `argv`/`argc` pair.
 *
 * Modifies the input string in-place by inserting null terminators. The returned
 * `argv` array points into the modified `cmdLine` buffer and does **not** need to
 * be freed separately.
 *
 * @param cmdLine Mutable command-line string. **Modified in place.**
 * @param argv    Output pointer that receives the `argv` array.
 * @return `argc` — the number of arguments in `argv`.
 */
int OsSplitCommandLine(char* cmdLine, char*** argv);

/**
 * @brief Returns `true` if the target file is newer than the control file.
 *
 * Compares last-modification timestamps. If either file does not exist, returns `false`.
 *
 * @param targetFn  Path to the file whose freshness is being tested.
 * @param controlFn Path to the reference file.
 * @return `true` if `targetFn` was modified more recently than `controlFn`.
 */
bool OsFileIsUpToDate(const char* targetFn, const char* controlFn);

/**
 * @brief Maps an entire file into memory with copy-on-write semantics.
 *
 * The returned pointer is valid until `OsFileUnmap()` is called. Writes to the
 * mapped region modify a private copy and are not reflected in the file.
 *
 * @param fn      Path to the file to map.
 * @param sizeOpt Optional output parameter that receives the size of the mapped region in bytes.
 *                Pass `nullptr` to ignore.
 * @return Pointer to the mapped region on success.
 * @retval nullptr Returned on failure (file not found, permission error, etc.).
 *
 * @post On success, the caller must call `OsFileUnmap()` to release the mapping.
 */
void* OsFileMap(const char* fn, size_t* sizeOpt = nullptr);

/**
 * @brief Maps a section of an already-opened file into memory.
 *
 * If `sizeOpt` is `nullptr` or `*sizeOpt` is 0, maps from `offset` to the end of the file.
 * On return, `*sizeOpt` (if non-null) receives the total number of bytes mapped.
 *
 * @param fileHandle Open file handle (Windows `HANDLE`).
 * @param offset     Byte offset within the file at which to start the mapping.
 * @param sizeOpt    In/out: desired size in bytes, or 0 to map to end-of-file.
 *                   On return, receives the actual number of bytes mapped.
 * @return Pointer to the mapped region on success.
 * @retval nullptr Returned on failure.
 *
 * @post On success, the caller must call `OsFileUnmap()` to release the mapping.
 * @note Windows-only overload. Use the `int fd` overload on POSIX platforms.
 */
#if QRE_PLATFORM_WINDOWS
void* OsFileMap(HANDLE fileHandle, size_t offset = 0, size_t* sizeOpt = nullptr);
#else
/**
 * @brief Maps a section of an already-opened file descriptor into memory.
 *
 * If `sizeOpt` is `nullptr` or `*sizeOpt` is 0, maps from `offset` to the end of the file.
 * On return, `*sizeOpt` (if non-null) receives the total number of bytes mapped.
 *
 * @param fd      Open file descriptor.
 * @param offset  Byte offset within the file at which to start the mapping.
 * @param sizeOpt In/out: desired size in bytes, or 0 to map to end-of-file.
 *                On return, receives the actual number of bytes mapped.
 * @return Pointer to the mapped region on success.
 * @retval nullptr Returned on failure.
 *
 * @post On success, the caller must call `OsFileUnmap()` to release the mapping.
 * @note POSIX-only overload. Use the `HANDLE` overload on Windows.
 */
void* OsFileMap(int fd, size_t offset = 0, size_t* sizeOpt = nullptr);
#endif

/**
 * @brief Unmaps a file region previously mapped with `OsFileMap()`.
 *
 * Passing `nullptr` is safe and has no effect.
 *
 * @param data Pointer returned by `OsFileMap()`, or `nullptr`.
 */
void OsFileUnmap(void* data);

/**
 * @brief Returns a pointer to the filename component of a path.
 *
 * Returns a pointer into `srcPath` itself — no allocation is performed.
 * If the path ends with a directory separator, returns a pointer to the terminating null.
 *
 * @param srcPath Null-terminated path string.
 * @return Pointer to the start of the filename within `srcPath`.
 */
const char* OsPathGetFilename(const char* srcPath);

/**
 * @brief Returns a pointer to the file extension component of a path (dot included).
 *
 * Returns a pointer into `srcPath` itself — no allocation is performed.
 * If the path has no extension, returns a pointer to the terminating null.
 *
 * @param srcPath Null-terminated path string.
 * @return Pointer to the '.' that begins the extension within `srcPath`, or end-of-string.
 */
const char* OsPathGetExtension(const char* srcPath);

/**
 * @brief Copies the directory component of a path into a destination buffer.
 *
 * The result includes the trailing directory separator. If `srcPath` contains no
 * directory separator, an empty string is written.
 *
 * @param dst     Destination buffer.
 * @param dstSize Size of the destination buffer in bytes.
 * @param srcPath Null-terminated source path.
 * @return `true` on success; `false` if the directory name was truncated.
 */
bool OsPathGetDirectory(char* dst, size_t dstSize, const char* srcPath);

/**
 * @brief Copies the base name of a path (filename without extension) into a destination buffer.
 *
 * @param dst     Destination buffer.
 * @param dstSize Size of the destination buffer in bytes.
 * @param srcPath Null-terminated source path.
 * @return `true` on success; `false` if the name was truncated.
 */
bool OsPathGetBaseName(char* dst, size_t dstSize, const char* srcPath);

/**
 * @brief Spawns a command and opens a pipe to the process's stdin or stdout.
 *
 * Wraps `popen()` on POSIX and `_popen()` on Windows.
 *
 * @param command Shell command string to execute.
 * @param mode    `"r"` to read from the process's stdout, `"w"` to write to its stdin.
 * @return `FILE*` pipe stream on success.
 * @retval nullptr Returned on failure.
 *
 * @post The caller must close the pipe with `OsPipeClose()`.
 */
FILE* OsPipeOpen(const char* command, const char* mode);

/**
 * @brief Closes a pipe opened with `OsPipeOpen()` and returns the process exit status.
 *
 * @param stream Pipe stream returned by `OsPipeOpen()`.
 * @return Exit status of the spawned process, or -1 on error.
 */
int OsPipeClose(FILE* stream);

/**
 * @brief Copies the directory containing the current executable into a destination buffer.
 *
 * The result includes the trailing directory separator.
 *
 * @param dst     Destination buffer.
 * @param dstSize Size of the destination buffer in bytes.
 * @return `true` on success; `false` if the path could not be determined or was truncated.
 */
bool OsGetExecutableDirectory(char* dst, size_t dstSize);

/**
 * @brief RAII wrapper around `OsFileMap()` / `OsFileUnmap()`.
 *
 * Automatically unmaps the file when the object goes out of scope.
 * Movable but not copyable. The mapped region is read-only by default (copy-on-write
 * semantics from `OsFileMap()`); cast to a non-const `T*` only if you intend to modify
 * a private copy.
 *
 * Usage:
 * @code
 *   UniqueFileMap<const char> map("path/to/file.bin");
 *   if (map) { // use map.Data(), map.Size() }
 * @endcode
 *
 * @tparam T Pointee type. Use `const char` for read-only byte access.
 */
template <typename T>
class UniqueFileMap
{
    T* m_data;
    size_t m_size;

public:
    /**
     * @brief Constructs an empty (unmapped) handle.
     */
    UniqueFileMap()
        : m_data(nullptr)
        , m_size(0)
    {
    }

    /**
     * @brief Constructs a handle that takes ownership of an existing mapping.
     *
     * @param data Pointer returned by `OsFileMap()`.
     * @param size Size of the mapped region in bytes.
     */
    UniqueFileMap(T* data, size_t size)
        : m_data(data)
        , m_size(size)
    {
    }

    /**
     * @brief Maps the specified file and takes ownership of the mapping.
     *
     * @param fn Path to the file to map.
     */
    explicit UniqueFileMap(const char* fn)
        : m_data(nullptr)
        , m_size(0)
    {
        m_data = static_cast<T*>(qre::OsFileMap(fn, &m_size));
    }

    /**
     * @brief Move constructor. Transfers ownership from `other`.
     */
    UniqueFileMap(UniqueFileMap&& other)
        : m_data(std::exchange(other.m_data, nullptr))
        , m_size(std::exchange(other.m_size, 0))
    {
    }

    UniqueFileMap(const UniqueFileMap& other) = delete;

    /**
     * @brief Destructor. Unmaps the file if a mapping is held.
     */
    ~UniqueFileMap() { qre::OsFileUnmap(m_data); }

    /**
     * @brief Move assignment. Swaps ownership with `other`.
     */
    UniqueFileMap& operator=(UniqueFileMap&& other)
    {
        std::swap(m_data, other.m_data);
        std::swap(m_size, other.m_size);
        return *this;
    }

    UniqueFileMap& operator=(const UniqueFileMap& other) = delete;

    /**
     * @brief Returns the size of the mapped region in bytes.
     */
    size_t Size() const { return m_size; }

    /**
     * @brief Returns a pointer to the start of the mapped region.
     *
     * @return Pointer to the mapped data, or `nullptr` if no mapping is held.
     */
    T* Data() const { return const_cast<UniqueFileMap*>(this)->m_data; }

    /**
     * @brief Implicit conversion to a pointer to the mapped data.
     *
     * Allows `if (map)` null checks and direct pointer use.
     */
    operator T*() const { return Data(); }

    /**
     * @brief Arrow operator for pointer-like access to the mapped data.
     */
    T* operator->() const { return Data(); }
};

} // namespace qre

#ifndef _MSC_VER
// Implementation of fopen_s for non-microsoft compilers.
// Does not support the additional mode flags that MS fopen_s does.
extern "C" int fopen_s(FILE** fp, const char* fn, const char* mode);
#endif //_MSC_VER

#endif //QRE_OS_H