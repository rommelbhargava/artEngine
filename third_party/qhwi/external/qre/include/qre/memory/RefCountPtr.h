//
//  RefCountPtr.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_REF_COUNT_PTR_H
#define QRE_REF_COUNT_PTR_H

#include <atomic>
#include <type_traits>
#include <utility>

namespace qre
{

/**
 * @brief Base class for intrusive reference counting with automatic `delete this` on zero.
 *
 * Derive your class from `RefCounterDelete` to give it reference-counted lifetime management:
 *
 * @code
 *   class MyObject : public RefCounterDelete { ... };
 *   RefCountPtr<MyObject> ptr = new MyObject(); // ref count starts at 1
 * @endcode
 *
 * The initial reference count is 1 (set in the constructor). The first `RefCountPtr` that
 * takes ownership should use `Attach()` rather than the raw-pointer constructor to avoid an
 * extra `AddRef()`.
 *
 * @note Thread-safe: `AddRef()` and `Release()` use atomic operations.
 * @note The destructor is virtual so that `delete this` in `Release()` correctly destroys
 *       the most-derived type.
 */
class RefCounterDelete
{
    std::atomic<uintptr_t> m_count;

public:
    /**
     * @brief Constructs the object with an initial reference count of 1.
     */
    RefCounterDelete()
        : m_count(1)
    {
    }

    virtual ~RefCounterDelete() {}

    /**
     * @brief Increments the reference count and returns the new value.
     *
     * @return New reference count after the increment.
     */
    uintptr_t AddRef()
    {
        // Increment only needs atomicity — no ordering with other data required.
        return m_count.fetch_add(1, std::memory_order_relaxed) + 1;
    }

    /**
     * @brief Decrements the reference count. Calls `delete this` when the count reaches zero.
     *
     * @return New reference count after the decrement. A return value of 0 means the object
     *         has been deleted.
     */
    uintptr_t Release()
    {
        // acq_rel ensures all writes to the object from other threads are visible
        // to this thread before it runs the destructor on the zero transition.
        uintptr_t newCount = m_count.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (newCount == 0)
        {
            delete this;
        }
        return newCount;
    }
};

/**
 * @brief Intrusive reference-counted smart pointer.
 *
 * Works with any object that exposes `AddRef()` and `Release()` methods (e.g. `RefCounterDelete`).
 * Copying increments the reference count; destruction decrements it.
 * Moving transfers ownership without changing the reference count.
 *
 * @tparam T Pointed-to type. Must expose `AddRef()` and `Release()`.
 *
 * @note To take ownership of a freshly created object (ref count already == 1), use `Attach()`
 *       rather than the raw-pointer constructor to avoid an unnecessary `AddRef()`.
 * @see MakeRefCountPtr
 */
template <typename T>
class RefCountPtr
{
    T* m_ptr;

public:
    /**
     * @brief Constructs a null pointer.
     */
    RefCountPtr()
        : m_ptr(nullptr)
    {
    }

    /**
     * @brief Constructs a null pointer from `nullptr`.
     */
    RefCountPtr(std::nullptr_t)
        : m_ptr(nullptr)
    {
    }

    /**
     * @brief Constructs from a raw pointer, calling `AddRef()` if non-null.
     *
     * @tparam U Type convertible to `T*`.
     * @param ptr Raw pointer to wrap. May be `nullptr`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr(U* ptr)
        : m_ptr(ptr)
    {
        if (ptr)
        {
            ptr->AddRef();
        }
    }

    /**
     * @brief Copy constructor. Calls `AddRef()` on the shared object.
     */
    RefCountPtr(const RefCountPtr& other)
        : RefCountPtr(other.m_ptr)
    {
    }

    /**
     * @brief Converting copy constructor. Calls `AddRef()` on the shared object.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr(const RefCountPtr<U>& other)
        : RefCountPtr(other.m_ptr)
    {
    }

    /**
     * @brief Converting move constructor. Transfers ownership without calling `AddRef()`.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr(RefCountPtr<U>&& other)
        : m_ptr(std::exchange(other.m_ptr, nullptr))
    {
    }

    /**
     * @brief Destructor. Calls `Release()` on the held object, if any.
     */
    ~RefCountPtr()
    {
        if (m_ptr)
        {
            m_ptr->Release();
        }
    }

    /**
     * @brief Assigns `nullptr`, releasing the currently held object.
     */
    RefCountPtr& operator=(std::nullptr_t)
    {
        if (m_ptr)
        {
            m_ptr->Release();
        }
        m_ptr = nullptr;
        return *this;
    }

    /**
     * @brief Assigns from a raw pointer. Calls `AddRef()` on the new object and `Release()`
     *        on the old one.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     * @param other Raw pointer to assign. May be `nullptr`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr& operator=(U* other)
    {
        if (other != m_ptr)
        {
            if (other)
            {
                other->AddRef();
            }
            if (m_ptr)
            {
                m_ptr->Release();
            }
            m_ptr = other;
        }
        return *this;
    }

    /**
     * @brief Copy assignment. Calls `AddRef()` on the new object and `Release()` on the old one.
     */
    RefCountPtr& operator=(const RefCountPtr& other) { return (*this = other.m_ptr); }

    /**
     * @brief Converting copy assignment.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr& operator=(const RefCountPtr<U>& other)
    {
        return (*this = other.m_ptr);
    }

    /**
     * @brief Converting move assignment. Transfers ownership without changing the reference count.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountPtr& operator=(RefCountPtr<U>&& other)
    {
        std::swap(other.m_ptr, m_ptr);
        return *this;
    }

    /**
     * @brief Takes ownership of `ptr` **without** calling `AddRef()`.
     *
     * Use this when the object was just created (ref count already == 1) or when the caller
     * is transferring an existing reference. Releases the previously held pointer, if any.
     *
     * @tparam U Type whose pointer is convertible to `T*`.
     * @param ptr Raw pointer to take ownership of. May be `nullptr`.
     */
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void Attach(U* ptr)
    {
        if (m_ptr == ptr)
        {
            return;
        }

        if (m_ptr)
        {
            m_ptr->Release();
        }

        m_ptr = ptr;
    }

    /**
     * @brief Releases ownership **without** calling `Release()`.
     *
     * The caller is responsible for eventually calling `Release()` on the returned pointer.
     *
     * @return The raw pointer that was held, or `nullptr` if the smart pointer was empty.
     * @post This smart pointer is set to `nullptr`.
     */
    T* Detach()
    {
        T* ptr = m_ptr;
        m_ptr = nullptr;

        return ptr;
    }

    /**
     * @brief Downcasts the held pointer to `RefCountPtr<U>` via `static_cast`.
     *
     * @tparam U Target type. Must be reachable via `static_cast<U*>` from `T*`.
     * @return A new `RefCountPtr<U>` sharing ownership of the object.
     */
    template <typename U, typename = decltype(static_cast<U*>(std::declval<T*>()))>
    RefCountPtr<U> CastTo() const
    {
        return RefCountPtr<U>(static_cast<U*>(m_ptr));
    }

    /**
     * @brief Returns the raw pointer.
     *
     * @return Held pointer, or `nullptr` if empty.
     */
    T* Get() const { return const_cast<RefCountPtr*>(this)->m_ptr; }

    /**
     * @brief Implicit conversion to the raw pointer type.
     */
    operator T*() const { return Get(); }

    /**
     * @brief Arrow operator for member access.
     */
    T* operator->() const { return Get(); }

    /**
     * @brief Address-of operator. Returns a pointer to the internal raw pointer.
     *
     * Useful for COM-style output parameters (`IFoo** ppFoo`).
     */
    T** operator&() const { return &(const_cast<RefCountPtr*>(this)->m_ptr); }
};

/**
 * @brief Wraps a raw pointer in a `RefCountPtr` without calling `AddRef()`.
 *
 * Equivalent to constructing a `RefCountPtr` and calling `Attach(ptr)`. Use this when
 * taking ownership of a freshly created object whose reference count is already 1.
 *
 * @tparam T Pointed-to type.
 * @param ptr Raw pointer to wrap. May be `nullptr`.
 * @return A `RefCountPtr<T>` that owns `ptr`.
 */
template <class T>
RefCountPtr<T> MakeRefCountPtr(T* ptr)
{
    RefCountPtr<T> r;
    r.Attach(ptr);

    return r;
}

}; // namespace qre

namespace std
{
template <typename T>
struct hash<qre::RefCountPtr<T>> : public hash<T*>
{
};
} // namespace std

#endif //QRE_REF_COUNT_PTR_H