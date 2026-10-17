//
//  StaticVector.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_STATIC_VECTOR_H
#define QRE_STATIC_VECTOR_H

#include <qre/common.h>
#include <compare>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>

namespace qre
{

// StaticVector::m_data intentionally uninitialized for performance reasons
#if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wuninitialized"
#elif defined(__GNUC__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wuninitialized"
#elif defined(_MSC_VER)
#    pragma warning(push)
#    pragma warning(disable : 26495) // Variable uninitialized https://learn.microsoft.com/en-us/cpp/code-quality/c26495
#endif

/**
 * @brief Vector with compile-time capacity and runtime size. No heap allocation.
 *
 * Supports copy, move, initializer-list construction, and all standard
 * `push_back` / `pop_back` / `insert` / `erase` / `emplace` operations.
 * Iterators are raw pointers (`T*`); any operation that changes the size may invalidate them.
 *
 * Capacity is fixed at compile time. `resize()` and `push_back()` assert if the new size
 * would exceed `Capacity`. Unlike `std::vector`, `StaticVector` does **not** reallocate;
 * exceeding capacity is a programming error.
 *
 * @tparam T        Element type.
 * @tparam Capacity Maximum number of elements.
 */
template <typename T, size_t Capacity>
class StaticVector
{
    alignas(T) char m_data[sizeof(T) * Capacity]; // Intentionally uninitialised for performance.
    size_t m_size = 0;

    // Destroys elements in [pbegin, pend). No-op for trivially destructible types.
    void destroy(T* pbegin, T* pend)
    {
        if constexpr (!std::is_trivially_destructible_v<T>)
        {
            QRE_ASSERT(pbegin != nullptr && pend != nullptr);

            for (T* i = pbegin; i < pend; ++i)
            {
                i->~T();
            }
        }
    }

    // Copy-assigns or copy-constructs elements from [data, data+size) into this vector,
    // then destroys any excess elements beyond `size`.
    void copyFrom(const T* data, size_t size)
    {
        size_t copySize = m_size;
        if (size < copySize)
        {
            copySize = size;
        }

        for (size_t i = 0; i < copySize; ++i) // assign
        {
            begin()[i] = data[i];
        }
        for (size_t i = copySize; i < size; ++i) // append
        {
            new (begin() + i) T(data[i]);
        }
        destroy(begin() + copySize, end()); // trim

        m_size = size;
    }

    // Move-assigns or move-constructs elements from [data, data+size) into this vector,
    // then destroys any excess elements beyond `size`.
    void moveFrom(T* data, size_t size)
    {
        size_t copySize = m_size;
        if (size < copySize)
        {
            copySize = size;
        }

        for (size_t i = 0; i < copySize; ++i) // assign
        {
            begin()[i] = std::move(data[i]);
        }
        for (size_t i = copySize; i < size; ++i) // append
        {
            new (begin() + i) T(std::move(data[i]));
        }
        destroy(begin() + copySize, end()); // trim

        m_size = size;
    }

public:
    using value_type = T;
    using iterator = T*;
    using const_iterator = const T*;
    using reference = T&;
    using const_reference = const T&;

    /**
     * @brief Default constructor. Constructs an empty vector.
     */
    StaticVector() = default;

    /**
     * @brief Copy constructor. Copies all elements from `rhs`.
     *
     * @param rhs Source vector.
     */
    StaticVector(const StaticVector& rhs) { copyFrom(rhs.data(), rhs.size()); }

    /**
     * @brief Move constructor. Moves all elements from `rhs`, then clears `rhs`.
     *
     * @param rhs Source vector. Left empty after the move.
     */
    StaticVector(StaticVector&& rhs)
    {
        moveFrom(rhs.data(), rhs.size());
        rhs.clear();
    }

    /**
     * @brief Constructs from an initializer list.
     *
     * @param init Elements to copy. Must not exceed `Capacity` elements.
     * @pre `init.size() <= Capacity`.
     */
    StaticVector(std::initializer_list<T> init) { copyFrom(init.begin(), init.size()); }

    /**
     * @brief Constructs a vector of `count` default-constructed elements.
     *
     * @param count Number of elements. Must be `<= Capacity`.
     * @pre `count <= Capacity`.
     */
    explicit StaticVector(size_t count) { resize(count); }

    /**
     * @brief Constructs a vector of `count` copies of `val`.
     *
     * @param count Number of elements. Must be `<= Capacity`.
     * @param val   Value to copy into each element.
     * @pre `count <= Capacity`.
     */
    StaticVector(size_t count, const T& val) { resize(count, val); }

    /**
     * @brief Copy assignment. Copies all elements from `rhs`.
     */
    StaticVector& operator=(const StaticVector& rhs)
    {
        if (&rhs != this)
        {
            copyFrom(rhs.data(), rhs.size());
        }

        return *this;
    }

    /**
     * @brief Move assignment. Moves all elements from `rhs`, then clears `rhs`.
     */
    StaticVector& operator=(StaticVector&& rhs)
    {
        if (&rhs != this)
        {
            moveFrom(rhs.data(), rhs.size());
            rhs.clear();
        }

        return *this;
    }

    /**
     * @brief Initializer-list assignment. Replaces the contents with the given list.
     *
     * @param init Elements to copy. Must not exceed `Capacity` elements.
     */
    StaticVector& operator=(std::initializer_list<T> init)
    {
        copyFrom(init.begin(), init.size());
        return *this;
    }

    /**
     * @brief Destructor. Destroys all live elements.
     */
    ~StaticVector() { destroy(begin(), end()); }

    /**
     * @brief Returns the compile-time maximum number of elements.
     */
    constexpr size_t capacity() const { return Capacity; }

    /**
     * @brief Returns the number of live elements.
     */
    size_t size() const { return m_size; }

    /**
     * @brief Returns a pointer to the first element, or `nullptr` if empty.
     */
    T* data() { return m_size ? begin() : nullptr; }

    /**
     * @brief Returns a const pointer to the first element, or `nullptr` if empty.
     */
    const T* data() const { return m_size ? begin() : nullptr; }

    /**
     * @brief Returns an iterator to the first element.
     */
    iterator begin() { return reinterpret_cast<iterator>(&m_data[0]); }

    /**
     * @brief Returns a const iterator to the first element.
     */
    const_iterator begin() const { return reinterpret_cast<const_iterator>(&m_data[0]); }

    /**
     * @brief Returns a reference to the first element.
     * @pre `size() > 0`.
     */
    reference front()
    {
        QRE_ASSERT_MSG(size() > 0, "Reading from empty StaticVector.");
        return *begin();
    }

    /**
     * @brief Returns a const reference to the first element.
     * @pre `size() > 0`.
     */
    const_reference front() const
    {
        QRE_ASSERT_MSG(size() > 0, "Reading from empty StaticVector.");
        return *begin();
    }

    /**
     * @brief Returns an iterator one past the last element.
     */
    iterator end() { return begin() + m_size; }

    /**
     * @brief Returns a const iterator one past the last element.
     */
    const_iterator end() const { return begin() + m_size; }

    /**
     * @brief Returns a reference to the last element.
     * @pre `size() > 0`.
     */
    reference back()
    {
        QRE_ASSERT_MSG(size() > 0, "Reading from empty StaticVector.");
        return *(end() - 1);
    }

    /**
     * @brief Returns a const reference to the last element.
     * @pre `size() > 0`.
     */
    const_reference back() const
    {
        QRE_ASSERT_MSG(size() > 0, "Reading from empty StaticVector.");
        return *(end() - 1);
    }

    /**
     * @brief Resizes the vector to `newSize` elements, default-constructing new ones.
     *
     * If `newSize > size()`, new elements are default-constructed. If `newSize < size()`,
     * excess elements are destroyed.
     *
     * @param newSize New size. Must be `<= Capacity`.
     * @pre `newSize <= Capacity`.
     */
    void resize(size_t newSize)
    {
        for (size_t i = m_size; i < newSize; ++i) // append
        {
            new (begin() + i) T();
        }
        destroy(begin() + newSize, end()); // trim
        m_size = newSize;
    }

    /**
     * @brief Resizes the vector to `newSize` elements, copy-constructing new ones from `val`.
     *
     * @param newSize New size. Must be `<= Capacity`.
     * @param val     Value to copy into each new element.
     * @pre `newSize <= Capacity`.
     */
    void resize(size_t newSize, const T& val)
    {
        QRE_ASSERT_MSG(newSize <= capacity(), "Can't resize StaticVector<T, %zu> to %zu", capacity(), newSize);

        for (size_t i = m_size; i < newSize; ++i) // append
        {
            new (begin() + i) T(val);
        }
        destroy(begin() + newSize, end()); // trim
        m_size = newSize;
    }

    /**
     * @brief Constructs a new element in-place at the given position.
     *
     * Elements at and after `where` are shifted right by one position.
     *
     * @tparam Args Constructor argument types.
     * @param where Iterator to the position before which the new element is inserted.
     *              Must be in `[begin(), end()]`.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @return Iterator to the newly inserted element.
     * @pre `size() < Capacity`.
     * @pre `begin() <= where && where <= end()`.
     */
    template <typename... Args>
    iterator emplace(const_iterator where, Args&&... args)
    {
        QRE_ASSERT(begin() <= where && where <= end());
        QRE_ASSERT_MSG(size() < capacity(), "Emplacing into full StaticVector.");

        T* ptr = const_cast<T*>(where);
        if (where == end())
        {
            new (ptr) T(std::forward<Args>(args)...);
        }
        else
        {
            T tmp(std::forward<Args>(args)...);

            iterator last = end() - 1;
            new (end()) T(std::move(*last));

            for (iterator pos = last; pos > where; --pos)
            {
                pos[0] = std::move(pos[-1]);
            }

            *ptr = std::move(tmp);
        }

        ++m_size;
        return ptr;
    }

    /**
     * @brief Constructs a new element in-place at the end of the vector.
     *
     * @tparam Args Constructor argument types.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @return Reference to the newly constructed element.
     * @pre `size() < Capacity`.
     */
    template <typename... Args>
    reference emplace_back(Args&&... args)
    {
        return *emplace(end(), std::forward<Args>(args)...);
    }

    /**
     * @brief Appends a new element (move) to the end of the vector.
     *
     * @param value Element to append.
     * @pre `size() < Capacity`.
     */
    void push_back(T&& value) { emplace(end(), std::move(value)); }

    /**
     * @brief Appends a new element (copy) to the end of the vector.
     *
     * @param value Element to append.
     * @pre `size() < Capacity`.
     */
    void push_back(const T& value) { emplace(end(), value); }

    /**
     * @brief Inserts a new element (move) before `where`.
     *
     * @param where Iterator to the insertion position. Must be in `[begin(), end()]`.
     * @param value Element to insert.
     * @return Iterator to the inserted element.
     * @pre `size() < Capacity`.
     */
    iterator insert(const_iterator where, T&& value) { return emplace(where, std::move(value)); }

    /**
     * @brief Inserts a new element (copy) before `where`.
     *
     * @param where Iterator to the insertion position. Must be in `[begin(), end()]`.
     * @param value Element to insert.
     * @return Iterator to the inserted element.
     * @pre `size() < Capacity`.
     */
    iterator insert(const_iterator where, const T& value) { return emplace(where, value); }

    /**
     * @brief Erases elements in the range `[first, last)`.
     *
     * Elements after `last` are shifted left to fill the gap.
     *
     * @param first Iterator to the first element to erase.
     * @param last  Iterator one past the last element to erase.
     * @return Iterator to the element that followed the last erased element.
     * @pre `begin() <= first <= end()` and `begin() <= last <= end()`.
     */
    iterator erase(iterator first, iterator last)
    {
        QRE_ASSERT(begin() <= first && first <= end());
        QRE_ASSERT(begin() <= last && last <= end());

        if (first < last)
        {
            iterator pos;
            for (pos = first; last < end();)
            {
                *pos++ = std::move(*last++);
            }

            destroy(pos, end());
            m_size = pos - begin();
            return first;
        }

        return last;
    }

    /**
     * @brief Erases the element at `pos`.
     *
     * @param pos Iterator to the element to erase. Must be in `[begin(), end())`.
     * @return Iterator to the element that followed the erased element.
     */
    iterator erase(iterator pos)
    {
        if (pos == end())
        {
            return pos;
        }

        return erase(pos, pos + 1);
    }

    /**
     * @brief Removes and destroys the last element.
     *
     * @pre `size() > 0`.
     */
    void pop_back()
    {
        QRE_ASSERT_MSG(size() > 0, "Popping from empty StaticVector.");
        destroy(end() - 1, end());
        --m_size;
    }

    /**
     * @brief Destroys all elements and resets the size to zero.
     */
    void clear()
    {
        destroy(begin(), end());
        m_size = 0;
    }

    /**
     * @brief Returns a reference to the element at `index`.
     *
     * @param index Zero-based index. Must be in `[0, size())`.
     * @pre `index < size()`.
     */
    reference operator[](size_t index)
    {
        QRE_ASSERT_MSG(index < size(), "Invalid index in StaticVector.");
        return begin()[index];
    }

    /**
     * @brief Returns a const reference to the element at `index`.
     *
     * @param index Zero-based index. Must be in `[0, size())`.
     * @pre `index < size()`.
     */
    const_reference operator[](size_t index) const
    {
        QRE_ASSERT_MSG(index < size(), "Invalid index in StaticVector.");
        return begin()[index];
    }

    /**
     * @brief Returns `true` if the vector contains no elements.
     */
    [[nodiscard]] bool empty() const { return size() == 0; }

    /**
     * @brief Three-way comparison with another `StaticVector` of potentially different capacity.
     *
     * Performs a lexicographic comparison using `operator<=>` on elements.
     *
     * @tparam N2 Capacity of the right-hand operand.
     */
    template <size_t N2>
    std::strong_ordering operator<=>(const StaticVector<T, N2>& rhs) const
    {
        auto b1 = begin();
        auto b2 = rhs.begin();
        auto e1 = end();
        auto e2 = rhs.end();

        for (;;)
        {
            if (b1 == e1)
            {
                return b2 == e2 ? std::strong_ordering::equal : std::strong_ordering::less;
            }
            else if (b2 == e2)
            {
                return std::strong_ordering::greater;
            }

            auto res = *b1 <=> *b2;
            if (res != 0)
            {
                return res;
            }

            ++b1;
            ++b2;
        }
    }

    /**
     * @brief Equality comparison with another `StaticVector` of potentially different capacity.
     *
     * @tparam N2 Capacity of the right-hand operand.
     * @return `true` if both vectors have the same size and all elements compare equal.
     */
    template <size_t N2>
    bool operator==(const StaticVector<T, N2>& rhs) const
    {
        if (size() != rhs.size())
        {
            return false;
        }

        for (size_t i = 0; i < m_size; i++)
        {
            if (begin()[i] != rhs.begin()[i])
            {
                return false;
            }
        }

        return true;
    }
};

#if defined(__clang__)
#    pragma clang diagnostic pop
#elif defined(__GNUC__)
#    pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#    pragma warning(pop)
#endif

} //namespace qre

#endif //QRE_STATIC_VECTOR_H