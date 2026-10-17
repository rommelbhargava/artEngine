//
//  StaticQueue.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_STATIC_QUEUE_H
#define QRE_STATIC_QUEUE_H

#include <qre/common.h>
#include <iterator>
#include <new>
#include <utility>

namespace qre
{

// StaticQueue::m_data intentionally uninitialized for performance reasons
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
 * @brief FIFO queue with compile-time capacity and no heap allocation.
 *
 * Elements are stored in a ring buffer. `m_get` and `m_put` are absolute indices that wrap
 * at `N`. `push()` / `emplace()` assert that the queue is not full. `force_push()` /
 * `force_emplace()` silently overwrite the oldest element when the queue is full.
 *
 * Iterators are random-access and index into the logical sequence `[0, size)`.
 *
 * @tparam T Element type.
 * @tparam N Maximum number of elements. Must be in `(0, PTRDIFF_MAX]`.
 *
 * @note `StaticQueue` is **not** copyable or movable; use it as a member or local variable only.
 * @note Any operation that changes the size may invalidate iterators.
 */
template <typename T, size_t N>
class StaticQueue
{
    static_assert(0 < N && N <= PTRDIFF_MAX, "Invalid size for StaticQueue.");

    alignas(T) char m_data[N * sizeof(T)]; // Intentionally uninitialised for performance.

    std::size_t m_get = 0;  ///< Index of the oldest element (read head); wraps at N.
    std::size_t m_put = 0;  ///< Index of the next write slot (write head); wraps at N.
    std::size_t m_size = 0; ///< Number of live elements currently in the queue.

    template <typename C, typename U>
    class iterator_base
    {
        C* m_queue;
        size_t m_idx;

    public:
        using value_type = U;
        using size_type = size_t;
        using difference_type = ptrdiff_t;
        using reference = value_type&;
        using pointer = value_type*;
        using iterator_category = std::random_access_iterator_tag;

        iterator_base()
            : m_queue(nullptr)
            , m_idx(0)
        {
        }

        iterator_base(C* queue, size_t idx)
            : m_queue(queue)
            , m_idx(idx)
        {
        }

        iterator_base(const iterator_base&) = default;
        iterator_base& operator=(const iterator_base&) = default;

        iterator_base& operator++()
        {
            ++m_idx;
            return *this;
        }

        iterator_base operator++(int)
        {
            iterator_base ret = *this;
            ++m_idx;
            return ret;
        }

        iterator_base& operator+=(ptrdiff_t count)
        {
            m_idx += count;
            return *this;
        }

        [[nodiscard]] iterator_base operator+(ptrdiff_t count) const
        {
            iterator_base tmp = *this;
            return tmp += count;
        }

        iterator_base& operator--()
        {
            --m_idx;
            return *this;
        }

        iterator_base operator--(int)
        {
            iterator_base ret = *this;
            --m_idx;
            return ret;
        }

        iterator_base& operator-=(ptrdiff_t count)
        {
            m_idx -= count;
            return *this;
        }

        [[nodiscard]] iterator_base operator-(ptrdiff_t count) const
        {
            iterator_base tmp = *this;
            return tmp -= count;
        }

        [[nodiscard]] difference_type operator-(const iterator_base& other) const
        {
            QRE_ASSERT_MSG(m_queue == other.m_queue, "Subtracting iterators from different queues.");
            return m_idx - other.m_idx;
        }

        [[nodiscard]] reference operator*() const
        {
            QRE_ASSERT(m_queue != nullptr);
            return (*m_queue)[m_idx];
        }

        [[nodiscard]] pointer operator->() const
        {
            QRE_ASSERT(m_queue != nullptr);
            return &(*m_queue)[m_idx];
        }

        [[nodiscard]] auto operator<=>(const iterator_base& other) const
        {
            QRE_ASSERT_MSG(m_queue == other.m_queue, "Comparing iterators from different queues.");
            return m_idx <=> other.m_idx;
        }

        [[nodiscard]] bool operator==(const iterator_base& other) const
        {
            QRE_ASSERT_MSG(m_queue == other.m_queue, "Comparing iterators from different queues.");
            return m_idx == other.m_idx;
        }
    };

    [[nodiscard]] T* data() { return reinterpret_cast<T*>(&m_data[0]); }

    [[nodiscard]] const T* data() const { return reinterpret_cast<const T*>(&m_data[0]); }

public:
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = value_type&;
    using const_reference = const value_type&;
    using iterator = iterator_base<StaticQueue<T, N>, T>;
    using const_iterator = iterator_base<const StaticQueue<T, N>, const T>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    StaticQueue() = default;

    StaticQueue(const StaticQueue& rhs) = delete;
    StaticQueue(StaticQueue&& rhs) = delete;

    /**
     * @brief Constructs the queue from an initializer list.
     *
     * @param init Elements to push. Must not exceed `N` elements.
     * @pre `init.size() <= N`.
     */
    StaticQueue(std::initializer_list<T> init)
    {
        QRE_ASSERT_MSG(init.size() <= N, "Initializer list too large for static queue.");

        for (const auto& elem : init)
        {
            push(elem);
        }
    }

    /**
     * @brief Destructor. Destroys all live elements.
     */
    ~StaticQueue() { clear(); }

    StaticQueue& operator=(const StaticQueue& rhs) = delete;
    StaticQueue& operator=(StaticQueue&& rhs) = delete;

    /**
     * @brief Removes and returns the oldest element (front of the queue).
     *
     * @return The removed element, moved out of the queue.
     * @pre `size() > 0`.
     */
    T pop()
    {
        QRE_ASSERT_MSG(size() > 0, "Popping from empty StaticQueue.");

        T* mem = data() + m_get;
        T val = std::move(*mem);
        mem->~T();

        m_size--;
        if (++m_get == N)
        {
            m_get = 0;
        }

        return val;
    }

    /**
     * @brief Constructs a new element in-place at the back of the queue.
     *
     * @tparam Args Constructor argument types.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @return Reference to the newly constructed element.
     * @pre `size() < N`.
     */
    template <typename... Args>
    T& emplace(Args&&... args)
    {
        QRE_ASSERT_MSG(size() < N, "Pushing onto full StaticQueue.");

        T* mem = data() + m_put;
        new (mem) T(std::forward<Args>(args)...);

        ++m_size;
        if (++m_put == N)
        {
            m_put = 0;
        }

        return *mem;
    }

    /**
     * @brief Pushes a new element (move) onto the back of the queue.
     *
     * @param value Element to push.
     * @pre `size() < N`.
     */
    void push(T&& value) { emplace(std::move(value)); }

    /**
     * @brief Pushes a new element (copy) onto the back of the queue.
     *
     * @param value Element to push.
     * @pre `size() < N`.
     */
    void push(const T& value) { emplace(value); }

    /**
     * @brief Constructs a new element in-place at the back, overwriting the oldest element
     *        if the queue is full.
     *
     * @tparam Args Constructor argument types.
     * @param args  Arguments forwarded to `T`'s constructor.
     * @return Reference to the newly constructed element.
     */
    template <typename... Args>
    T& force_emplace(Args&&... args)
    {
        if (m_size == N)
        {
            pop();
        }
        return emplace(std::forward<Args>(args)...);
    }

    /**
     * @brief Pushes a new element (move) onto the back, overwriting the oldest element if full.
     *
     * @param value Element to push.
     */
    void force_push(T&& value) { force_emplace(std::move(value)); }

    /**
     * @brief Pushes a new element (copy) onto the back, overwriting the oldest element if full.
     *
     * @param value Element to push.
     */
    void force_push(const T& value) { force_emplace(value); }

    /** @brief Returns an iterator to the oldest (front) element. */
    [[nodiscard]] iterator begin() { return iterator(this, 0); }

    /** @brief Returns a const iterator to the oldest (front) element. */
    [[nodiscard]] const_iterator begin() const { return const_iterator(this, 0); }

    /** @brief Returns a const iterator to the oldest (front) element. */
    [[nodiscard]] const_iterator cbegin() const { return const_iterator(this, 0); }

    /** @brief Returns an iterator one past the newest (back) element. */
    [[nodiscard]] iterator end() { return iterator(this, m_size); }

    /** @brief Returns a const iterator one past the newest (back) element. */
    [[nodiscard]] const_iterator end() const { return const_iterator(this, m_size); }

    /** @brief Returns a const iterator one past the newest (back) element. */
    [[nodiscard]] const_iterator cend() const { return const_iterator(this, m_size); }

    /** @brief Returns a reverse iterator to the newest (back) element. */
    [[nodiscard]] reverse_iterator rbegin() { return reverse_iterator(end()); }

    /** @brief Returns a const reverse iterator to the newest (back) element. */
    [[nodiscard]] const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }

    /** @brief Returns a const reverse iterator to the newest (back) element. */
    [[nodiscard]] const_reverse_iterator crbegin() const { return const_reverse_iterator(cend()); }

    /** @brief Returns a reverse iterator one before the oldest (front) element. */
    [[nodiscard]] reverse_iterator rend() { return reverse_iterator(begin()); }

    /** @brief Returns a const reverse iterator one before the oldest (front) element. */
    [[nodiscard]] const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }

    /** @brief Returns a const reverse iterator one before the oldest (front) element. */
    [[nodiscard]] const_reverse_iterator crend() const { return const_reverse_iterator(cbegin()); }

    /**
     * @brief Returns a reference to the element at logical index `index`.
     *
     * Index 0 is the oldest element (front); index `size()-1` is the newest (back).
     * The ring-buffer wrap is handled internally.
     *
     * @param index Logical index in `[0, size())`.
     * @pre `index >= 0 && index < size()`.
     */
    [[nodiscard]] reference operator[](difference_type index)
    {
        QRE_ASSERT(index >= 0);
        QRE_ASSERT(size_t(index) < m_size);
        index += m_get;
        if (static_cast<size_t>(index) >= N)
        {
            index -= N;
        }
        return data()[index];
    }

    /**
     * @brief Returns a const reference to the element at logical index `index`.
     *
     * @param index Logical index in `[0, size())`.
     * @pre `index >= 0 && index < size()`.
     */
    [[nodiscard]] const_reference operator[](difference_type index) const
    {
        QRE_ASSERT(index >= 0);
        QRE_ASSERT(size_t(index) < m_size);
        index += m_get;
        if (static_cast<size_t>(index) >= N)
        {
            index -= N;
        }
        return data()[index];
    }

    /**
     * @brief Destroys all live elements and resets the queue to empty.
     */
    void clear()
    {
        T* mem = data();
        for (size_t i = 0; i < m_size; ++i)
        {
            size_t idx = m_get + i;
            if (idx == N)
            {
                idx = 0;
            }

            mem[idx].~T();
        }
        m_get = m_put = 0;
        m_size = 0;
    }

    /**
     * @brief Returns a reference to the oldest (front) element.
     * @pre `size() > 0`.
     */
    [[nodiscard]] reference front() { return (*this)[0]; }

    /**
     * @brief Returns a const reference to the oldest (front) element.
     * @pre `size() > 0`.
     */
    [[nodiscard]] const_reference front() const { return (*this)[0]; }

    /**
     * @brief Returns a reference to the newest (back) element.
     * @pre `size() > 0`.
     */
    [[nodiscard]] reference back() { return (*this)[m_size - 1]; }

    /**
     * @brief Returns a const reference to the newest (back) element.
     * @pre `size() > 0`.
     */
    [[nodiscard]] const_reference back() const { return (*this)[m_size - 1]; }

    /**
     * @brief Returns the maximum number of elements the queue can hold.
     *
     * @return The compile-time capacity `N`.
     */
    [[nodiscard]] constexpr size_t capacity() const { return N; }

    /**
     * @brief Returns the number of live elements currently in the queue.
     */
    [[nodiscard]] inline size_t size() const { return m_size; }

    /**
     * @brief Returns `true` if the queue contains no elements.
     */
    [[nodiscard]] inline bool empty() const { return m_size == 0; }
};

#if defined(__clang__)
#    pragma clang diagnostic pop
#elif defined(__GNUC__)
#    pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#    pragma warning(pop)
#endif

} //namespace qre

#endif //QRE_STATIC_QUEUE_H