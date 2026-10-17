//
//  threads.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#include <qre/os/threads.h>
#include <qre/math/vecmath.h>

namespace qre
{

// Sentinel job function used to signal worker threads to exit.
// When a worker pops a job with this function pointer it breaks out of its loop.
static void workerThreadQuitFn(size_t, size_t, uintptr_t, uintptr_t) {}

JobBatch::JobBatch(ThreadPool& pool, JobFn fn)
    : m_pool(pool)
    , m_fn(fn)
    , m_event(nullptr)
    , m_jobCount(0)
    , m_finishedJobs(0)
{
    m_event = pool.GetEvent();
    QRE_ASSERT(m_event);
}

JobBatch::~JobBatch()
{
    Wait();
    m_pool.ReleaseEvent(m_event);
}

void JobBatch::Push(uintptr_t arg1, uintptr_t arg2)
{
    // Atomically claim the next batch index. Reset the completion event on the first push
    // so that a subsequent Wait() will block until all jobs in this batch have finished.
    const size_t batchIdx = m_jobCount++;
    if (batchIdx == 0)
    {
        m_event->Reset();
    }

    ThreadPool::Job job;
    job.fn = m_fn;
    job.batchIdx = batchIdx;
    job.arg1 = arg1;
    job.arg2 = arg2;
    job.batch = this;

    m_pool.Push(job);
}

// Called by a worker thread after completing one job in this batch.
// Sets the completion event when the last job finishes.
void JobBatch::OnJobFinished()
{
    if (++m_finishedJobs == m_jobCount)
    {
        m_event->Set();
    }
}

void JobBatch::Wait()
{
    m_event->Wait();
}

// Main loop for each worker thread.
// Pops jobs from the shared queue and executes them until a quit sentinel is received.
void ThreadPool::workerThread()
{
    // Claim a unique thread index by atomically incrementing the worker count.
    const size_t threadIdx = m_workerCount++;

    for (;;)
    {
        // Pop() blocks until a job is available.
        Job j = m_queue.Pop();
        j.fn(threadIdx, j.batchIdx, j.arg1, j.arg2);
        if (j.batch)
        {
            j.batch->OnJobFinished();
        }

        // The quit sentinel is processed like a normal job so that OnJobFinished() is
        // called before we exit, allowing Uninit() to observe the correct worker count.
        if (j.fn == workerThreadQuitFn)
        {
            break;
        }
    }

    --m_workerCount;
}

void ThreadPool::threadFunc(ThreadPool& pool)
{
    pool.workerThread();
}

ThreadPool::ThreadPool()
    : m_workerCount(0)
    , m_freeEvents(UINT32_MAX)
{
    for (auto& event : m_batchEvents)
    {
        event.Init(false, true);
    }
}

ThreadPool::~ThreadPool()
{
    if (m_workerCount > 0)
    {
        Uninit();
    }
}

void ThreadPool::Init(size_t numWorkers)
{
    QRE_ASSERT_MSG(m_workerCount == 0, "Double initializing ThreadPool.");

    // Detach each thread immediately; lifetime is managed via m_workerCount.
    for (size_t i = 0; i < numWorkers; ++i)
    {
        std::thread newThread([this] { threadFunc(*this); });
        newThread.detach();
    }

    // Spin until all worker threads have incremented m_workerCount and are ready to pop jobs.
    while (m_workerCount < numWorkers)
    {
        YieldProcessor();
    }
}

void ThreadPool::Uninit()
{
    QRE_ASSERT_MSG(m_workerCount > 0, "Double uninitializing ThreadPool.");

    // Push one quit sentinel per worker thread. Each worker will exit its loop after
    // processing its sentinel, decrement m_workerCount, and terminate.
    JobBatch quitBatch(*this, workerThreadQuitFn);
    for (size_t i = 0, workerCount = m_workerCount; i < workerCount; ++i)
    {
        quitBatch.Push(0, 0);
    }
    quitBatch.Wait(); // Wait for all sentinels to be processed.

    // Spin until all worker threads have decremented m_workerCount and fully exited.
    while (m_workerCount != 0)
    {
        YieldProcessor();
    }
}

size_t ThreadPool::GetWorkerCount() const
{
    return m_workerCount;
}

// Acquire a free Event from the pool using a lock-free bitmask.
// Each bit in m_freeEvents represents one slot in m_batchEvents: 1 = free, 0 = in use.
// Returns nullptr if all 32 event slots are currently in use.
Event* ThreadPool::GetEvent()
{
    for (;;)
    {
        // Optimistically read the free-event bitmask and find the lowest set bit.
        const uint32_t freeEvents = m_freeEvents;
        const int idx = math::ffs(freeEvents) - 1;
        if (idx < 0)
        {
            // All slots are in use.
            return nullptr;
        }

        // Atomically clear the bit to claim the slot.
        const uint32_t oldFree = m_freeEvents.fetch_and(~(1u << idx), std::memory_order_relaxed);
        if ((oldFree & (1u << idx)) != 0)
        {
            // We successfully claimed the slot.
            return &m_batchEvents[idx];
        }

        // NOTE: Another thread claimed this event slot between the optimistic load and
        // the atomic update. Yield briefly and retry rather than spinning aggressively.
        YieldProcessor();
    }

    QRE_UNREACHABLE();
}

void ThreadPool::ReleaseEvent(Event* event)
{
    QRE_ASSERT(event != nullptr);

    const ptrdiff_t i = event - &m_batchEvents[0];
    QRE_ASSERT_MSG(0 <= i && i < ptrdiff_t(std::size(m_batchEvents)), "Freeing a non-pool event.");

    const uint32_t oldVal = m_freeEvents.fetch_or(1u << i, std::memory_order_relaxed);
    QRE_ASSERT_MSG((oldVal & (1u << i)) == 0, "Freeing an already-freed pool event.");
}

void ThreadPool::Push(const Job& job)
{
    QRE_ASSERT_MSG(m_workerCount > 0, "Pushing onto uninitialized ThreadPool.");
    QRE_ASSERT(job.fn != nullptr);
    m_queue.Push(job);
}

} //namespace qre
