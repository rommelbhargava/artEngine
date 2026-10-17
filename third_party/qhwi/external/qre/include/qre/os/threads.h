//
//  threads.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#ifndef QRE_THREADS_H
#define QRE_THREADS_H

#include <qre/os/os.h>
#include <qre/memory/align.h>

#ifndef YieldProcessor
#    if defined(_M_X64) || defined(__x86_64__)
#        define YieldProcessor() _mm_pause()
#    elif defined(_M_ARM64)
#        define YieldProcessor() __yield()
#    elif defined(__aarch64__)
#        include <arm_acle.h>
#        define YieldProcessor() __yield()
#    else
#        error "Unknown platform"
#    endif
#endif

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <shared_mutex>
#include <thread>

namespace qre
{

/**
 * @brief Synchronisation primitive that can be waited on by one or more threads.
 *
 * Supports two reset modes:
 * - **Auto-reset** (default): the event resets automatically after a single `Wait()` returns,
 *   waking exactly one waiter.
 * - **Manual-reset**: the event stays set until `Reset()` is called explicitly, waking all
 *   waiters.
 *
 * On Windows, backed by a Win32 `HANDLE`; on other platforms, by a `std::mutex` +
 * `std::condition_variable`.
 *
 * @note `Init()` must be called before any other method.
 * @note Copy construction and copy assignment are deleted.
 */
class Event
{
public:
    Event();
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;
    ~Event();

    /**
     * @brief Initialises the event. Must be called before Set/Reset/Wait/Poll.
     *
     * @param autoReset If `true`, the event resets automatically after waking one waiter.
     *                  If `false`, the event stays set until `Reset()` is called.
     * @param set       Initial signalled state of the event.
     */
    void Init(bool autoReset = true, bool set = false);

    /**
     * @brief Signals the event, waking one waiter (auto-reset) or all waiters (manual-reset).
     *
     * @pre `Init()` has been called.
     */
    void Set();

    /**
     * @brief Clears the event so that subsequent `Wait()` calls will block.
     *
     * @pre `Init()` has been called.
     */
    void Reset();

    /**
     * @brief Blocks the calling thread until the event is set.
     *
     * In auto-reset mode, the event is cleared before this function returns so that
     * exactly one waiter is released per `Set()` call.
     *
     * @pre `Init()` has been called.
     */
    void Wait();

    /**
     * @brief Returns `true` if the event is currently set without blocking.
     *
     * In auto-reset mode, clears the event if it was set.
     *
     * @return `true` if the event was set at the time of the call.
     * @pre `Init()` has been called.
     */
    bool Poll();

private:
#if QRE_PLATFORM_WINDOWS
    HANDLE m_event;
#else
    std::mutex m_mutex;
    std::condition_variable m_cond;
    bool m_initialized;
    bool m_signalled;
    bool m_autoReset;
#endif
};

/**
 * @brief Multi-producer, multi-consumer thread-safe blocking queue backed by external storage.
 *
 * `Pop()` blocks until an item is available; `Push()` blocks until space is available.
 * Capacity is determined by the `data`/`dataSizeBytes` parameters passed at construction or
 * to `Init()`.
 *
 * On Windows, uses `SRWLOCK` + `CONDITION_VARIABLE` for efficient shared-read locking.
 * On other platforms, uses `std::shared_mutex` + `std::condition_variable_any`.
 *
 * @tparam T Element type. Must be movable.
 *
 * @note This class does **not** own its backing memory. Use `FixedAsyncQueue` for an
 *       owning variant with compile-time capacity.
 * @note `Init()` must be called before `Push()` or `Pop()` if the default constructor is used.
 */
template <typename T>
class AsyncQueue
{
#if QRE_PLATFORM_WINDOWS
    // Win32 can sleep on a condition variable and release a reader/writer lock atomically.
    // pthreads/STL cannot and require an extra mutex by way of condition_variable_any.
    SRWLOCK m_lock;
    CONDITION_VARIABLE m_itemsAvailable;
    CONDITION_VARIABLE m_spaceAvailable;
#else
    std::shared_mutex m_lock;
    std::condition_variable_any m_itemsAvailable;
    std::condition_variable_any m_spaceAvailable;
#endif
    char* m_data;
    size_t m_capacity;
    std::atomic_size_t m_get; // first space available for reading, low bit is wrap parity
    std::atomic_size_t m_put; // first space available for writing, low bit is wrap parity

public:
    /**
     * @brief Constructs an uninitialised queue. Call `Init()` before use.
     */
    inline AsyncQueue()
#if QRE_PLATFORM_WINDOWS
        : m_lock(SRWLOCK_INIT)
        , m_itemsAvailable(CONDITION_VARIABLE_INIT)
        , m_spaceAvailable(CONDITION_VARIABLE_INIT)
#else
        : m_lock()
        , m_itemsAvailable()
        , m_spaceAvailable()
#endif
        , m_data(nullptr)
        , m_capacity(0)
        , m_get(0)
        , m_put(0)
    {
    }

    /**
     * @brief Constructs a queue backed by the provided external storage.
     *
     * @param data          Pointer to the backing buffer. Must be aligned to `alignof(T)`.
     * @param dataSizeBytes Size of the backing buffer in bytes. Capacity = `dataSizeBytes / sizeof(T)`.
     */
    inline AsyncQueue(void* data, size_t dataSizeBytes)
#if QRE_PLATFORM_WINDOWS
        : m_lock(SRWLOCK_INIT)
        , m_itemsAvailable(CONDITION_VARIABLE_INIT)
        , m_spaceAvailable(CONDITION_VARIABLE_INIT)
#else
        : m_lock()
        , m_itemsAvailable()
        , m_spaceAvailable()
#endif
        , m_get(0)
        , m_put(0)
    {
        QRE_ASSERT(IsAligned(data, alignof(T)));

        m_data = static_cast<char*>(data);
        m_capacity = dataSizeBytes / sizeof(T);
    }

    /**
     * @brief Initialises the queue with external backing storage.
     *
     * May only be called when the queue is empty.
     *
     * @param data          Pointer to the backing buffer. Must be aligned to `alignof(T)`.
     * @param dataSizeBytes Size of the backing buffer in bytes.
     *
     * @pre The queue must be empty (`m_get == m_put`).
     */
    inline void Init(void* data, size_t dataSizeBytes)
    {
        QRE_ASSERT_MSG(m_get == m_put, "Re-initializing non-empty AsyncQueue");
        QRE_ASSERT(IsAligned(data, alignof(T)));

        m_data = static_cast<char*>(data);
        m_capacity = dataSizeBytes / sizeof(T);
    }

    /**
     * @brief Removes and returns the next item from the queue, blocking if the queue is empty.
     *
     * Uses a shared (reader) lock so multiple consumers can dequeue concurrently.
     *
     * @return The dequeued item, moved out of the queue.
     * @pre The queue has been initialised with a non-zero capacity.
     */
    inline T Pop()
    {
        QRE_ASSERT_MSG(m_data != nullptr && m_capacity > 0, "Popping from uninitialized AsyncQueue.");

        auto predicate = [this]() { return m_get != m_put; };

#if QRE_PLATFORM_WINDOWS
        AcquireSRWLockShared(&m_lock);
#else
        std::shared_lock lock(m_lock);
#endif

        size_t old, get, idx;
        for (;;)
        {
#if QRE_PLATFORM_WINDOWS
            while (!predicate())
            {
                SleepConditionVariableSRW(&m_itemsAvailable, &m_lock, INFINITE, CONDITION_VARIABLE_LOCKMODE_SHARED);
            }
#else
            m_itemsAvailable.wait(lock, predicate);
#endif

            old = m_get;
            get = old + 2;
            idx = old >> 1;
            if (idx == m_capacity - 1)
            {
                get = ~get & 1;
            }

            // The lock already provides acquire/release ordering; relaxed suffices for the CAS.
            if (m_get.compare_exchange_weak(old, get, std::memory_order_relaxed, std::memory_order_relaxed))
            {
                break;
            }

            YieldProcessor();
        }

        T* data = reinterpret_cast<T*>(&m_data[idx * sizeof(T)]);
        T val = std::move(*data);
        data->~T();

#if QRE_PLATFORM_WINDOWS
        ReleaseSRWLockShared(&m_lock);
        WakeConditionVariable(&m_spaceAvailable);
#else
        lock.unlock();
        m_spaceAvailable.notify_one();
#endif

        return val;
    }

    /**
     * @brief Constructs an item in-place at the back of the queue, blocking if the queue is full.
     *
     * Uses an exclusive (writer) lock. Arguments are forwarded to `T`'s constructor via
     * placement-new.
     *
     * @tparam Args Constructor argument types.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @pre The queue has been initialised with a non-zero capacity.
     */
    template <typename... Args>
    inline void Push(Args&&... args)
    {
        QRE_ASSERT_MSG(m_data != nullptr && m_capacity > 0, "Pushing onto uninitialized AsyncQueue.");

        auto predicate = [this]() { return (m_put ^ m_get) != 1; };
#if QRE_PLATFORM_WINDOWS
        AcquireSRWLockExclusive(&m_lock);
        while (!predicate())
        {
            SleepConditionVariableSRW(&m_spaceAvailable, &m_lock, INFINITE, 0);
        }
#else
        std::unique_lock lock(m_lock);
        m_spaceAvailable.wait(lock, predicate);
#endif

        size_t old, put, idx;
        old = m_put;
        put = old + 2;
        idx = old >> 1;
        if (idx == m_capacity - 1)
        {
            put = ~put & 1;
        }

        // write data
        T* data = reinterpret_cast<T*>(&m_data[idx * sizeof(T)]);
        new (data) T(std::forward<Args>(args)...);
        // The exclusive lock provides release ordering; relaxed suffices for the store.
        m_put.store(put, std::memory_order_relaxed);

#if QRE_PLATFORM_WINDOWS
        ReleaseSRWLockExclusive(&m_lock);
        WakeConditionVariable(&m_itemsAvailable);
#else
        lock.unlock();
        m_itemsAvailable.notify_one();
#endif
    }
};

/**
 * @brief `AsyncQueue` that owns its backing store with a compile-time capacity.
 *
 * Inherits all `AsyncQueue` methods. The backing buffer is stored inline as a member,
 * so no separate allocation is required.
 *
 * @tparam T Element type. Must be movable.
 * @tparam N Maximum number of elements.
 */
template <typename T, size_t N>
class FixedAsyncQueue : public AsyncQueue<T>
{
    alignas(T) char m_data[N * sizeof(T)];

public:
    FixedAsyncQueue()
        : AsyncQueue<T>(m_data, N * sizeof(T))
    {
    }
};

class ThreadPool;

/**
 * @brief Signature for a job function executed by a `ThreadPool` worker thread.
 *
 * @param workerThreadIdx Zero-based index of the worker thread executing this job.
 * @param batchIdx        Zero-based index of this job within its `JobBatch`.
 * @param arg1            First user-defined argument passed to `JobBatch::Push()`.
 * @param arg2            Second user-defined argument passed to `JobBatch::Push()`.
 */
typedef void (*JobFn)(size_t workerThreadIdx, size_t batchIdx, uintptr_t arg1, uintptr_t arg2);

/**
 * @brief A batch of jobs submitted to a `ThreadPool`.
 *
 * Create a `JobBatch`, call `Push()` for each work item, then call `Wait()` to block until
 * all items have been processed by worker threads.
 *
 * Example:
 * @code
 *   JobBatch batch(pool, myJobFn);
 *   for (size_t i = 0; i < count; ++i) batch.Push(i, 0);
 *   batch.Wait();
 * @endcode
 *
 * @note `JobBatch` is **not** movable or copyable.
 * @note The `JobBatch` object must outlive all jobs it has submitted.
 */
class JobBatch
{
public:
    /**
     * @brief Constructs a batch associated with the given pool and job function.
     *
     * @param pool The thread pool that will execute the jobs.
     * @param fn   The function to invoke for each work item.
     */
    JobBatch(ThreadPool& pool, JobFn fn);
    ~JobBatch();

    JobBatch(JobBatch&&) = delete;

    /**
     * @brief Enqueues one work item for execution on a worker thread.
     *
     * @param arg1 First user-defined argument forwarded verbatim to the job function.
     * @param arg2 Second user-defined argument forwarded verbatim to the job function.
     */
    void Push(uintptr_t arg1, uintptr_t arg2);

    /**
     * @brief Blocks until all previously `Push()`ed jobs have finished executing.
     */
    void Wait();

private:
    ThreadPool& m_pool;
    JobFn m_fn;
    Event* m_event;
    std::atomic_size_t m_jobCount;
    std::atomic_size_t m_finishedJobs;

    friend class ThreadPool;
    void OnJobFinished();
};

/**
 * @brief Thread pool backed by a fixed-size async job queue.
 *
 * Lifecycle: construct → `Init(numWorkers)` → push jobs / use `JobBatch` → `Uninit()` → destruct.
 *
 * @note `Init()` and `Uninit()` are **not** thread-safe; call them from a single owner thread.
 * @note `Push()` is thread-safe and may be called from any thread after `Init()`.
 */
class ThreadPool
{
public:
    /**
     * @brief Internal job descriptor.
     *
     * Prefer using `JobBatch` rather than constructing `Job` objects directly.
     */
    struct Job
    {
        JobFn fn = nullptr;        ///< Function to invoke on a worker thread.
        size_t batchIdx = 0;       ///< Index of this job within its batch (passed to `fn`).
        uintptr_t arg1 = 0;        ///< First user-defined argument forwarded to `fn`.
        uintptr_t arg2 = 0;        ///< Second user-defined argument forwarded to `fn`.
        JobBatch* batch = nullptr; ///< Owning batch; used to signal completion.
    };

    ThreadPool();
    ~ThreadPool();

    /**
     * @brief Spawns worker threads and starts processing jobs.
     *
     * @param numWorkers Number of worker threads to create.
     * @note Not thread-safe. Call from a single owner thread.
     */
    void Init(size_t numWorkers);

    /**
     * @brief Drains the queue, terminates all worker threads, and releases resources.
     *
     * @note Not thread-safe. Call from a single owner thread.
     */
    void Uninit();

    /**
     * @brief Enqueues a job for execution on a worker thread.
     *
     * Thread-safe. May be called from any thread after `Init()`.
     *
     * @param job The job descriptor to enqueue.
     */
    void Push(const Job& job);

    /**
     * @brief Returns the number of active worker threads.
     *
     * @return Worker thread count.
     */
    size_t GetWorkerCount() const;

    /**
     * @brief Acquires a pooled `Event` for manual job synchronisation.
     *
     * @return Pointer to an initialised `Event`. Must be returned via `ReleaseEvent()`.
     * @note Prefer `JobBatch` over this lower-level API.
     */
    Event* GetEvent();

    /**
     * @brief Returns a previously acquired `Event` to the pool.
     *
     * @param event Pointer previously returned by `GetEvent()`.
     */
    void ReleaseEvent(Event* event);

private:
    FixedAsyncQueue<Job, 256> m_queue;
    std::atomic_size_t m_workerCount;

    // Not a FixedObjectPool since we don't want to re-initialize on every call to GetEvent().
    Event m_batchEvents[32];
    std::atomic_uint32_t m_freeEvents;

    void workerThread();
    static void threadFunc(ThreadPool& pool);
};

} //namespace qre

#endif //QRE_THREADS_H