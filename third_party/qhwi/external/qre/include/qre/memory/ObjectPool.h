//
//  ObjectPool.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_OBJECT_POOL_H
#define QRE_OBJECT_POOL_H

#include <qre/common.h>

namespace qre
{

/**
 * @brief Fixed-capacity pool allocator for objects of type `T`.
 *
 * Memory is provided externally (or by `FixedObjectPool`) and is **not** heap-allocated by
 * this class. `Alloc()` constructs an object in-place and returns a pointer to it, or
 * `nullptr` if the pool is full. `Free()` calls the destructor and returns the slot to the
 * internal free list.
 *
 * Indices are stable: a pointer returned by `Alloc()` remains valid until `Free()` is called
 * on it. Use `PoolIndex()` to convert a pointer back to its index.
 *
 * @tparam T Element type. Must be default-constructible for the no-argument `Alloc()` overload.
 *
 * @note `Clear()` resets the pool without calling any destructors. Only use it when all live
 *       objects have already been destroyed or are trivially destructible.
 * @note Copy construction and copy assignment are deleted.
 */
template <typename T>
class ObjectPool
{
protected:
    /**
     * @brief Internal storage node.
     *
     * Each node is either a live `T` (accessed via `elem`) or a free-list link (accessed via
     * `next`). `next == 0` means "end of free list"; stored values are 1-based indices to
     * avoid ambiguity with the null sentinel.
     */
    union Node
    {
        alignas(T) char elem[sizeof(T)];
        uint32_t next;
    };

private:
    Node* m_pool;
    uint32_t m_capacity;
    uint32_t m_size;
    uint32_t m_freeList;

    // Reserves a slot from the pool without constructing an object.
    // Returns a pointer to the raw storage, or nullptr if the pool is full.
    T* allocRaw()
    {
        QRE_ASSERT_MSG(m_capacity > 0, "Allocating from uninitialized ObjectPool");

        uint32_t idx = m_size;

        if (m_freeList > 0)
        {
            // Reuse a previously freed slot (1-based index stored in free list).
            idx = m_freeList - 1;
            m_freeList = m_pool[idx].next;
        }
        else if (m_size >= m_capacity)
        {
            return nullptr;
        }

        ++m_size;

        return reinterpret_cast<T*>(&m_pool[idx].elem);
    }

public:
    /**
     * @brief Constructs an uninitialised pool. Call the `(void*, size_t)` constructor or
     *        use `FixedObjectPool` to provide backing storage before calling `Alloc()`.
     */
    inline ObjectPool()
        : m_pool(nullptr)
        , m_capacity(0)
        , m_size(0)
        , m_freeList(0)
    {
    }

    /**
     * @brief Constructs a pool backed by the provided external storage.
     *
     * @param data          Pointer to the backing buffer. Must be aligned to `alignof(Node)`.
     * @param dataSizeBytes Size of the backing buffer in bytes.
     *                      Capacity = `dataSizeBytes / sizeof(Node)`.
     */
    inline ObjectPool(void* data, size_t dataSizeBytes)
    {
        QRE_ASSERT(IsAligned(data, alignof(Node)));
        QRE_ASSERT(dataSizeBytes / sizeof(Node) <= UINT32_MAX);

        m_pool = static_cast<Node*>(data);
        m_capacity = uint32_t(dataSizeBytes / sizeof(Node));
        m_size = 0;
        m_freeList = 0;
    }

    /**
     * @brief Move constructor. Transfers ownership of the backing store from `other`.
     */
    inline ObjectPool(ObjectPool&& other)
        : m_pool(std::exchange(other.m_pool, nullptr))
        , m_capacity(std::exchange(other.m_capacity, 0))
        , m_size(std::exchange(other.m_size, 0))
        , m_freeList(std::exchange(other.m_freeList, 0))
    {
    }

    /**
     * @brief Move assignment. Swaps the backing store with `other`.
     */
    inline ObjectPool& operator=(ObjectPool&& other)
    {
        std::swap(m_pool, other.m_pool);
        std::swap(m_capacity, other.m_capacity);
        std::swap(m_size, other.m_size);
        std::swap(m_freeList, other.m_freeList);
        return *this;
    }

    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;

    /**
     * @brief Returns the number of currently allocated objects.
     */
    inline uint32_t Size() const { return m_size; }

    /**
     * @brief Returns the maximum number of objects the pool can hold.
     */
    inline uint32_t MaxSize() const { return m_capacity; }

    /**
     * @brief Resets the pool to empty without calling any destructors.
     *
     * Safe only when `T` is trivially destructible, or when all live objects have already
     * been destroyed by the caller.
     *
     * @warning Does **not** call destructors on live objects. Use `Free()` for each live
     *          object if `T` has a non-trivial destructor.
     */
    inline void Clear()
    {
        m_size = 0;
        m_freeList = 0;
    }

    /**
     * @brief Default-constructs a new object in the pool and returns a pointer to it.
     *
     * @return Pointer to the newly constructed object.
     * @retval nullptr Returned when the pool is full.
     * @pre The pool has been initialised with a non-zero capacity.
     */
    inline T* Alloc()
    {
        T* elem = allocRaw();
        if (elem)
        {
            return new (elem) T();
        }
        return nullptr;
    }

    /**
     * @brief Constructs a new object in-place with the given arguments and returns a pointer.
     *
     * @tparam Args Constructor argument types.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @return Pointer to the newly constructed object.
     * @retval nullptr Returned when the pool is full.
     * @pre The pool has been initialised with a non-zero capacity.
     */
    template <typename... Args>
    inline T* Alloc(Args&&... args)
    {
        T* elem = allocRaw();
        if (elem)
        {
            return new (elem) T(std::forward<Args>(args)...);
        }
        return nullptr;
    }

    /**
     * @brief Destroys the object and returns its slot to the free list.
     *
     * Calls `elem->~T()` before recycling the slot. Passing `nullptr` is safe and has no effect.
     *
     * @param elem Pointer previously returned by `Alloc()`, or `nullptr`.
     * @pre `elem` was returned by a prior call to `Alloc()` on this pool and has not yet been freed.
     */
    inline void Free(T* elem)
    {
        if (elem)
        {
            int idx = PoolIndex(elem);
            QRE_ASSERT_MSG(idx >= 0, "Freeing element not in ObjectPool.");

            elem->~T();
            m_pool[idx].next = m_freeList;
            m_freeList = (uint32_t)idx + 1;
            --m_size;
        }
    }

    /**
     * @brief Returns the pool index of the given element pointer.
     *
     * @param elem Pointer to query.
     * @return Zero-based index of the element within the pool.
     * @retval -1 Returned if `elem` does not point into this pool's backing store.
     */
    inline int PoolIndex(const T* elem) const
    {
        const char* begin = reinterpret_cast<const char*>(m_pool);
        const char* end = begin + m_capacity * sizeof(Node);
        const char* entry = reinterpret_cast<const char*>(elem);

        if (begin <= entry && entry < end && IsAligned(entry, alignof(Node)))
        {
            return (int)((entry - begin) / sizeof(Node));
        }
        else
        {
            return -1;
        }
    }

    /**
     * @brief Returns a pointer to the element at the given pool index.
     *
     * @param idx Zero-based pool index.
     * @return Pointer to the element storage at `idx`.
     * @retval nullptr Returned if `idx` is out of range.
     *
     * @warning Does **not** check liveness — the slot may be free. Use `PoolIndex()` to
     *          validate that a pointer belongs to this pool.
     */
    inline T* At(int idx)
    {
        if ((uint32_t)idx < m_capacity)
        {
            return reinterpret_cast<T*>(&m_pool[idx].elem);
        }
        else
        {
            return nullptr;
        }
    }

    /**
     * @brief Returns a const pointer to the element at the given pool index.
     *
     * @param idx Zero-based pool index.
     * @return Const pointer to the element storage at `idx`.
     * @retval nullptr Returned if `idx` is out of range.
     *
     * @warning Does **not** check liveness — the slot may be free.
     */
    inline const T* At(int idx) const
    {
        if ((uint32_t)idx < m_capacity)
        {
            return reinterpret_cast<T*>(&m_pool[idx].elem);
        }
        else
        {
            return nullptr;
        }
    }

    /**
     * @brief Subscript operator. Returns a const reference to the element at `idx`.
     *
     * @param idx Zero-based pool index. Must be in `[0, MaxSize())`.
     * @pre `idx < MaxSize()`.
     */
    inline const T& operator[](int idx) const
    {
        QRE_ASSERT_MSG((uint32_t)idx < m_capacity, "Invalid index.");
        return *reinterpret_cast<T*>(&m_pool[idx].elem);
    }

    /**
     * @brief Subscript operator. Returns a mutable reference to the element at `idx`.
     *
     * @param idx Zero-based pool index. Must be in `[0, MaxSize())`.
     * @pre `idx < MaxSize()`.
     */
    inline T& operator[](int idx)
    {
        QRE_ASSERT_MSG((uint32_t)idx < m_capacity, "Invalid index.");
        return *reinterpret_cast<T*>(&m_pool[idx].elem);
    }
};

/**
 * @brief `ObjectPool` that owns its backing store with a compile-time capacity.
 *
 * Prefer this over `ObjectPool<T>` when the maximum number of objects is known at compile
 * time, as it avoids a separate heap allocation for the backing store.
 *
 * @tparam T        Element type.
 * @tparam Capacity Maximum number of objects.
 */
template <typename T, size_t Capacity>
class FixedObjectPool : public ObjectPool<T>
{
    typename ObjectPool<T>::Node m_data[Capacity];

public:
    FixedObjectPool()
        : ObjectPool<T>(m_data, Capacity * sizeof(T))
    {
    }
};

} //namespace qre

#endif //QRE_OBJECT_POOL_H