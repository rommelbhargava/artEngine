//
//  BumpAllocator.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_BUMP_ALLOCATOR_H
#define QRE_BUMP_ALLOCATOR_H

#include <qre/common.h>
#include <qre/memory/align.h>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>

namespace qre
{

/**
 * @brief Linear allocator that supports fast append-only allocation with scoped rewind.
 *
 * `Alloc()` reserves raw storage, while `New()` and `NewArray()` also construct objects in place.
 * Individual allocations cannot be freed arbitrarily. Instead, callers restore the allocator to a
 * previously recorded size with `Restore()` or clear the entire arena with `Clear()`.
 *
 * Types with non-trivial destructors are automatically destroyed when their allocation range is
 * discarded, unless they opt out by deriving from `BumpAllocator::NoAutoDestruct`.
 *
 * @note This type manages external storage and therefore follows Rule of Five-style ownership
 *       semantics: copy is disabled, move is supported, and destruction clears any live objects.
 * @note A default-constructed allocator is not ready for allocation until constructed with backing
 *       storage or initialized with `Init()`.
 */
class BumpAllocator
{
    uint8_t* m_base;
    size_t m_capacity;
    size_t m_size;
    size_t m_dtorCount;
#ifndef NDEBUG
    size_t m_highWater;
#endif

    struct Dtor
    {
        size_t count;
        void* obj;
        void (*destroy)(void*, size_t);
    };

    inline void* allocRaw(size_t sz, size_t align, bool dtor)
    {
        QRE_ASSERT_MSG(m_base != nullptr, "BumpAllocator not initialized.");

        uint8_t* base = m_base;
        uint8_t* ret = AlignUp(base + m_size, align);

        size_t dtorCount = m_dtorCount + size_t(dtor);
        size_t newUsed = size_t(ret - base) + sz;
        if (newUsed > (m_capacity - dtorCount * sizeof(Dtor)))
        {
            return nullptr;
        }

        m_size = newUsed;
#ifndef NDEBUG
        if (m_size > m_highWater)
        {
            m_highWater = m_size;
        }
#endif

        return ret;
    }

    template <typename T>
    inline void addDtor(T* mem, size_t count)
    {
        Dtor* dtor = OffsetToPointer<Dtor>(m_base, m_capacity) - m_dtorCount - 1;
        QRE_ASSERT_MSG(OffsetToPointer<Dtor>(m_base, m_size) < dtor, "Destructor callback underflow.");

        dtor->count = count;
        dtor->obj = mem;
        dtor->destroy = [](void* obj, size_t count)
        {
            T* objs = static_cast<T*>(obj);
            for (size_t i = 0; i < count; ++i)
            {
                objs[i].~T();
            }
        };
        ++m_dtorCount;
    }

public:
    /**
     * @brief Marker base class that disables automatic destructor registration in `BumpAllocator`.
     *
     * Types deriving from this marker are treated as manually managed even if they have non-trivial
     * destructors.
     */
    class NoAutoDestruct
    {
    };

    inline BumpAllocator()
        : m_base(nullptr)
        , m_capacity(0)
        , m_size(0)
        , m_dtorCount(0)
#ifndef NDEBUG
        , m_highWater(0)
#endif
    {
    }

    inline BumpAllocator(void* base, size_t capacity)
        : m_base(static_cast<uint8_t*>(base))
        , m_capacity(AlignDown(capacity, alignof(Dtor)))
        , m_size(0)
        , m_dtorCount(0)
#ifndef NDEBUG
        , m_highWater(0)
#endif
    {
        QRE_ASSERT_MSG(capacity == 0 || base != nullptr, "Initializing BumpAllocator with null base and non-zero capacity");
    }

    inline BumpAllocator(BumpAllocator&& other) noexcept
        : m_base(std::exchange(other.m_base, nullptr))
        , m_capacity(std::exchange(other.m_capacity, 0))
        , m_size(std::exchange(other.m_size, 0))
        , m_dtorCount(std::exchange(other.m_dtorCount, 0))
#ifndef NDEBUG
        , m_highWater(std::exchange(other.m_highWater, 0))
#endif
    {
    }

    inline ~BumpAllocator() { Clear(); }

    BumpAllocator& operator=(BumpAllocator&& other) noexcept
    {
        std::swap(m_base, other.m_base);
        std::swap(m_capacity, other.m_capacity);
        std::swap(m_size, other.m_size);
        std::swap(m_dtorCount, other.m_dtorCount);
#ifndef NDEBUG
        std::swap(m_highWater, other.m_highWater);
#endif

        return *this;
    }

    BumpAllocator(const BumpAllocator&) = delete;
    BumpAllocator& operator=(const BumpAllocator&) = delete;

    /**
     * @brief Returns the base address of the backing storage.
     *
     * @return Mutable pointer to the start of the allocator storage, or `nullptr` if uninitialized.
     */
    inline void* Base() { return m_base; }

    /**
     * @brief Returns the base address of the backing storage.
     *
     * @return Pointer to the start of the allocator storage, or `nullptr` if uninitialized.
     */
    inline const void* Base() const { return m_base; }

    /**
     * @brief Returns the total usable storage capacity in bytes.
     */
    inline size_t Capacity() const { return m_capacity; }

    /**
     * @brief Returns the number of payload bytes currently consumed.
     */
    inline size_t Size() const { return m_size; }

    /**
     * @brief Returns the remaining space available for future allocations.
     *
     * @return Remaining byte capacity after accounting for destructor bookkeeping entries.
     */
    inline size_t Available() const { return m_capacity - m_size - m_dtorCount * sizeof(Dtor); }
#ifndef NDEBUG
    /**
     * @brief Returns the maximum payload usage observed since initialization.
     */
    inline size_t HighWater() const { return m_highWater; }
#endif

    /**
     * @brief Initializes a default-constructed allocator with external storage.
     *
     * @param base     Start of the backing storage.
     * @param capacity Size of the backing storage in bytes.
     *
     * @pre `base != nullptr || capacity == 0`
     * @pre The allocator must not already own initialized storage.
     */
    inline void Init(void* base, size_t capacity)
    {
        QRE_ASSERT_MSG(m_capacity == 0, "Re-initializing non-empty bump allocator.");
        QRE_ASSERT_MSG(capacity == 0 || base != nullptr, "Initializing BumpAllocator with null base and non-zero capacity");

        m_base = static_cast<uint8_t*>(base);
        m_capacity = AlignDown(capacity, alignof(Dtor));
#ifndef NDEBUG
        m_highWater = 0;
#endif
    }

    /**
     * @brief Allocates raw aligned storage from the arena.
     *
     * @param size  Number of bytes to allocate.
     * @param align Required alignment in bytes.
     * @return Pointer to the reserved storage on success.
     *
     * @retval nullptr Returned if insufficient storage remains.
     * @note This function does not construct objects or register destructors.
     */
    inline void* Alloc(size_t size, size_t align = alignof(size_t)) { return allocRaw(size, align, false); }

    /**
     * @brief Allocates storage for a single object and constructs it in place.
     *
     * @tparam T    Object type.
     * @tparam Args Constructor argument types.
     * @param args  Constructor arguments forwarded to `T`.
     * @return Pointer to the constructed object on success.
     *
     * @retval nullptr Returned if insufficient storage remains.
     * @post If `T` has a non-trivial destructor and does not derive from `NoAutoDestruct`, destruction is automatically registered.
     */
    template <typename T, typename... Args>
    inline T* New(Args&&... args)
    {
        static_assert(!std::is_array_v<T>, "Use NewArray to construct an array.");

        constexpr bool needsDtor = !std::is_trivially_destructible_v<T> && !std::is_base_of_v<NoAutoDestruct, T>;
        T* mem = static_cast<T*>(allocRaw(sizeof(T), alignof(T), needsDtor));
        if (mem)
        {
            new (mem) T(std::forward<Args>(args)...);

            // Place a destructor callback at the end of the pool, if needed
            if constexpr (needsDtor)
            {
                addDtor(mem, 1);
            }
        }
        return mem;
    }

    /**
     * @brief Allocates storage for an array and default-constructs each element.
     *
     * @tparam T Element type.
     * @param count Number of elements to construct.
     * @param align Required alignment in bytes.
     * @return Pointer to the first element on success.
     *
     * @retval nullptr Returned if insufficient storage remains.
     */
    template <typename T>
    inline T* NewArray(size_t count, size_t align = alignof(T))
    {
        static_assert(!std::is_array_v<T>, "Can't allocate array of array. Allocate the base type.");

        constexpr bool needsDtor = !std::is_trivially_destructible_v<T> && !std::is_base_of_v<NoAutoDestruct, T>;
        T* mem = static_cast<T*>(allocRaw(sizeof(T) * count, align, needsDtor));
        if (mem)
        {
            for (size_t i = 0; i < count; ++i)
            {
                new (&mem[i]) T();
            }

            // Place a destructor callback at the end of the pool, if needed
            if constexpr (needsDtor)
            {
                addDtor(mem, count);
            }
        }
        return mem;
    }

    /**
     * @brief Allocates storage for an array and copy-constructs each element from a value.
     *
     * @tparam T Element type.
     * @param count Number of elements to construct.
     * @param val   Source value copied into each element.
     * @param align Required alignment in bytes.
     * @return Pointer to the first element on success.
     *
     * @retval nullptr Returned if insufficient storage remains.
     */
    template <typename T>
    inline T* NewArray(size_t count, const T& val, size_t align = alignof(T))
    {
        static_assert(!std::is_array_v<T>, "Can't allocate array of array. Allocate the base type.");

        constexpr bool needsDtor = !std::is_trivially_destructible_v<T> && !std::is_base_of_v<NoAutoDestruct, T>;
        T* mem = static_cast<T*>(allocRaw(sizeof(T) * count, align, needsDtor));
        if (mem)
        {
            for (size_t i = 0; i < count; ++i)
            {
                new (&mem[i]) T(val);
            }

            // Place a destructor callback at the end of the pool, if needed
            if constexpr (needsDtor)
            {
                addDtor(mem, count);
            }
        }
        return mem;
    }

    /**
     * @brief Restores the allocator to a previously recorded size and destroys discarded live objects.
     *
     * @param newSize Target size previously returned by `Size()`.
     *
     * @pre `newSize <= Size()`
     * @note Calling `Restore()` with an arbitrary byte offset is invalid because it can split live objects.
     */
    inline void Restore(size_t newSize)
    {
        QRE_ASSERT(newSize <= m_size);

        size_t dtorCount = m_dtorCount;
        Dtor* dtor = OffsetToPointer<Dtor>(m_base, m_capacity) - dtorCount;
        const char* deadZone = OffsetToPointer<const char>(m_base, newSize);
        while (dtorCount > 0 && reinterpret_cast<const char*>(dtor->obj) >= deadZone)
        {
            dtor->destroy(dtor->obj, dtor->count);
            --dtorCount;
            ++dtor;
        }

        m_size = newSize;
        m_dtorCount = dtorCount;
    }

    /**
     * @brief Clears the allocator and destroys all registered live objects.
     *
     * @note This does not reset the debug high-water mark.
     */
    inline void Clear() { Restore(0); }
};

/**
 * @brief RAII scope guard for temporary allocations from a `BumpAllocator`.
 *
 * Records the allocator size at construction and restores that mark on destruction.
 *
 * @note This is a move-disabled scope type whose destructor performs the rewind operation.
 */
class MemArena
{
    BumpAllocator& m_mem;
    size_t m_mark;

public:
    explicit inline MemArena(BumpAllocator& mem)
        : m_mem(mem)
        , m_mark(mem.Size())
    {
    }

    inline ~MemArena() { m_mem.Restore(m_mark); }

    MemArena(const MemArena&) = delete;
    MemArena& operator=(const MemArena&) = delete;

    /**
     * @brief Returns the underlying allocator used by this arena.
     */
    inline BumpAllocator& Allocator() const { return m_mem; }

    /**
     * @brief Convenience pass-through for `BumpAllocator::Alloc`.
     */
    inline void* Alloc(size_t size, size_t align = alignof(size_t)) { return m_mem.Alloc(size, align); }

    /**
     * @brief Convenience pass-through for `BumpAllocator::New`.
     */
    template <typename T, typename... Args>
    inline T* New(Args&&... args)
    {
        return m_mem.New<T>(std::forward<Args>(args)...);
    }

    /**
     * @brief Convenience pass-through for default-constructing arrays in the underlying allocator.
     */
    template <typename T>
    inline T* NewArray(size_t count, size_t align = alignof(T))
    {
        return m_mem.NewArray<T>(count, align);
    }

    /**
     * @brief Convenience pass-through for value-initialized array construction in the underlying allocator.
     */
    template <typename T>
    inline T* NewArray(size_t count, const T& val, size_t align = alignof(T))
    {
        return m_mem.NewArray<T>(count, val, align);
    }
};

} //namespace qre

#endif //QRE_BUMP_ALLOCATOR_H
