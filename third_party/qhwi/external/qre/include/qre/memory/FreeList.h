//
//  FreeList.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_FREE_LIST_H
#define QRE_FREE_LIST_H

#include <qre/math/vecmath.h>
#include <utility>

namespace qre
{

/**
 * @brief Bitmap-based free list that tracks up to `capacity` slots using 64-bit words.
 *
 * Each bit in the internal bitmap represents one slot: 0 = free, 1 = allocated.
 * `Alloc()` returns the index of a free slot in O(1) amortised time using a find-first-set
 * (ffs) operation. `Free()` clears the corresponding bit and updates a lowest-free-block hint
 * so the next `Alloc()` does not scan from the beginning.
 *
 * The list does **not** own the objects stored at each index; callers are responsible for
 * object construction and destruction.
 *
 * @note `Init()` must be called before `Alloc()` or `Free()`.
 */
class FreeList
{
public:
    /**
     * @brief Initialises the free list for the given number of slots.
     *
     * Allocates a heap bitmap large enough to track `capacity` slots and marks all slots free.
     * Must be called exactly once before any `Alloc()` or `Free()` calls.
     *
     * @param capacity Total number of slots to manage.
     */
    void Init(size_t capacity)
    {
        m_capacity = capacity;
        m_blockCount = (capacity + 63) / 64;
        m_usedBlocks = new uint64_t[m_blockCount];
        memset(m_usedBlocks, 0, m_blockCount * sizeof(uint64_t));
    }

    /**
     * @brief Destructor. Releases the internal bitmap.
     */
    ~FreeList() { delete[] m_usedBlocks; }

    FreeList() = default;
    FreeList(const FreeList&) = delete;
    FreeList& operator=(const FreeList&) = delete;

    FreeList(FreeList&& other) noexcept
        : m_capacity(std::exchange(other.m_capacity, 0))
        , m_size(std::exchange(other.m_size, 0))
        , m_blockCount(std::exchange(other.m_blockCount, 0))
        , m_lowestFreeBlockIdx(std::exchange(other.m_lowestFreeBlockIdx, 0))
        , m_usedBlocks(std::exchange(other.m_usedBlocks, nullptr))
    {
    }

    FreeList& operator=(FreeList&& other) noexcept
    {
        std::swap(m_capacity, other.m_capacity);
        std::swap(m_size, other.m_size);
        std::swap(m_blockCount, other.m_blockCount);
        std::swap(m_lowestFreeBlockIdx, other.m_lowestFreeBlockIdx);
        std::swap(m_usedBlocks, other.m_usedBlocks);
        return *this;
    }

    /**
     * @brief Allocates a free slot and returns its index.
     *
     * Uses a find-first-set operation on the inverted bitmap word pointed to by the
     * lowest-free-block hint, giving O(1) amortised allocation.
     *
     * @return Index of the allocated slot in `[0, capacity)`.
     * @retval -1 Returned when all slots are occupied.
     * @pre `Init()` has been called.
     */
    int Alloc()
    {
        if (m_size >= m_capacity)
        {
            return -1;
        }

        size_t blockIdx = m_lowestFreeBlockIdx;
        uint64_t block = m_usedBlocks[blockIdx];
        QRE_ASSERT(~block != 0);

        size_t bitIdx = size_t(math::ffs(~block) - uint64_t(1));
        uint64_t bitMask = uint64_t(1) << bitIdx;

        size_t index = blockIdx * 64 + bitIdx;
        if (index >= m_capacity)
        {
            return -1;
        }

        m_usedBlocks[blockIdx] |= bitMask;
        while (m_lowestFreeBlockIdx < m_blockCount && ~m_usedBlocks[m_lowestFreeBlockIdx] == 0)
        {
            ++m_lowestFreeBlockIdx;
        }
        m_size++;
        return int(index);
    }

    /**
     * @brief Marks the slot at `index` as free.
     *
     * `index` must be a value previously returned by `Alloc()`. Calling `Free()` on an
     * already-free slot is a double-free and triggers an assertion.
     *
     * @param index Slot index to release. Must be in `[0, capacity)` and currently allocated.
     * @pre `Init()` has been called.
     * @pre `index` was returned by a prior call to `Alloc()` and has not yet been freed.
     */
    void Free(int index)
    {
        size_t idx = size_t(index);
        QRE_ASSERT_MSG(idx < m_capacity, "FreeList index %zu out of range", idx);

        size_t blockIdx = idx >> 6;
        uint64_t bitIdx = idx & 63;
        uint64_t bitMask = uint64_t(1) << bitIdx;

        QRE_ASSERT_MSG((m_usedBlocks[blockIdx] & bitMask) == bitMask, "Double free of FreeList item %zu", idx);

        m_usedBlocks[blockIdx] &= ~bitMask;
        if (blockIdx < m_lowestFreeBlockIdx)
        {
            m_lowestFreeBlockIdx = blockIdx;
        }

        --m_size;
    }

private:
    size_t m_capacity = 0;            ///< Total number of slots.
    size_t m_size = 0;                ///< Number of currently allocated slots.
    size_t m_blockCount = 0;          ///< Number of 64-bit words in m_usedBlocks.
    size_t m_lowestFreeBlockIdx = 0;  ///< Index of the first word that may contain a free bit (optimisation hint).
    uint64_t* m_usedBlocks = nullptr; ///< Heap-allocated bitmap; bit i of word j represents slot j*64+i.
};

} // namespace qre

#endif //QRE_FREE_LIST_H