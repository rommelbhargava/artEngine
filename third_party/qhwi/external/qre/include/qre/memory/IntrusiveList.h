//
//  IntrusiveList.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_INTRUSIVE_LIST_H
#define QRE_INTRUSIVE_LIST_H

#include <qre/memory/BumpAllocator.h>
#include <functional>
#include <utility>

namespace qre
{

/**
 * @brief Circular doubly-linked intrusive list that does **not** own its nodes.
 *
 * The intrusive design has several advantages over a traditional linked list:
 * -# **Fewer allocations and indirections.** List pointers live inside the object itself,
 *    so no separate node allocation is required.
 * -# **Multiple simultaneous memberships.** A single object can be on multiple lists at
 *    once without extra indirections.
 * -# **Self-removal.** An object can remove itself from its list(s), simplifying bookkeeping.
 *
 * The trade-off is that recovering the owning object from a `Node*` requires the
 * `QRE_INTRUSIVE_LIST_NODE_OWNER` macro (see below).
 *
 * **Usage:** add one `IntrusiveList<T>::Node` member to your class for each list it can
 * belong to, and create a corresponding `IntrusiveList<T>` for each list.
 *
 * @code
 *   class Foo {
 *       qre::IntrusiveList<Foo>::Node listANode;
 *       qre::IntrusiveList<Foo>::Node listBNode;
 *   };
 *
 *   qre::IntrusiveList<Foo> listA, listB;
 *
 *   // Forward iteration:
 *   for (auto* i = listA.Begin(); i != listA.End(); i = i->Next()) {
 *       Foo* pFoo = QRE_INTRUSIVE_LIST_NODE_OWNER(i, listANode);
 *   }
 *
 *   // Iteration with removal (cache Next() before Remove()):
 *   for (auto* i = listB.Begin(), *pNext; i != listB.End(); i = pNext) {
 *       pNext = i->Remove();
 *       Foo* pFoo = QRE_INTRUSIVE_LIST_NODE_OWNER(i, listBNode);
 *   }
 * @endcode
 *
 * @tparam T The type of object whose nodes are stored in the list.
 */

/// @brief Recovers a pointer to the owning object from a `Node*` and the member name.
/// @hideinitializer
// Convert from an IntrusiveListNode* to a pointer to the object that contains it.
#define QRE_INTRUSIVE_LIST_NODE_OWNER(listNode, memberName)                                                                                                                        \
    reinterpret_cast<typename std::remove_reference_t<decltype(*listNode)>::ContainerType*>(                                                                                       \
        reinterpret_cast<char*>(listNode) - offsetof(typename std::remove_reference_t<decltype(*listNode)>::ContainerType, memberName))
#define QRE_CONST_INTRUSIVE_LIST_NODE_OWNER(listNode, memberName)                                                                                                                  \
    reinterpret_cast<typename const std::remove_reference_t<decltype(*listNode)>::ContainerType*>(                                                                                 \
        reinterpret_cast<const char*>(listNode) - offsetof(typename std::remove_reference_t<decltype(*listNode)>::ContainerType, memberName))

template <typename T>
class IntrusiveList
{
public:
    /**
     * @brief Intrusive list node. Add one member of this type to your object for each list it can belong to.
     *
     * The node is self-referential when not on a list (both `m_pPrev` and `m_pNext` point to
     * `this`). The destructor automatically unlinks the node from any list it is on.
     */
    class Node
    {
    public:
        using ContainerType = T;

        inline Node()
            : m_pPrev(this)
            , m_pNext(this)
        {
        }

        /**
         * @brief Move constructor. Splices this node into the position occupied by `other`,
         *        then resets `other` to an empty (self-referential) state.
         */
        inline Node(Node&& other) noexcept
        {
            m_pPrev = other.m_pPrev;
            m_pNext = other.m_pNext;

            // Fix up the neighbours to point at the new node address.
            m_pNext->m_pPrev = this;
            m_pPrev->m_pNext = this;

            // Leave `other` in a valid, empty state.
            other.m_pNext = &other;
            other.m_pPrev = &other;
        }

        /**
         * @brief Move assignment. Unlinks this node from its current list, splices it into
         *        the position occupied by `other`, then resets `other` to empty.
         */
        inline Node& operator=(Node&& other) noexcept
        {
            // Unlink from the current list.
            m_pPrev->m_pNext = m_pNext;
            m_pNext->m_pPrev = m_pPrev;

            m_pPrev = other.m_pPrev;
            m_pNext = other.m_pNext;

            // Fix up the neighbours to point at the new node address.
            m_pNext->m_pPrev = this;
            m_pPrev->m_pNext = this;

            // Leave `other` in a valid, empty state.
            other.m_pNext = &other;
            other.m_pPrev = &other;

            return *this;
        }

        /**
         * @brief Destructor. Automatically unlinks the node from its list, keeping the list consistent.
         */
        inline ~Node()
        {
            m_pPrev->m_pNext = m_pNext;
            m_pNext->m_pPrev = m_pPrev;
        }

        /** @brief Returns the next node in the list. */
        inline const Node* Next() const { return m_pNext; }

        /** @brief Returns the next node in the list. */
        inline Node* Next() { return m_pNext; }

        /** @brief Returns the previous node in the list. */
        inline const Node* Prev() const { return m_pPrev; }

        /** @brief Returns the previous node in the list. */
        inline Node* Prev() { return m_pPrev; }

        /**
         * @brief Removes the node from its list and returns a pointer to the next node.
         *
         * After removal the node is in a valid, empty (self-referential) state and may be
         * inserted into another list.
         *
         * @return Pointer to the node that followed this one before removal.
         */
        inline Node* Remove()
        {
            Node* pNext = m_pNext;

            m_pPrev->m_pNext = m_pNext;
            m_pNext->m_pPrev = m_pPrev;
            m_pPrev = this;
            m_pNext = this;

            return pNext;
        }

        /**
         * @brief Inserts this node immediately before `pNextNode`.
         *
         * @param pNextNode The node before which to insert. Must not be `nullptr` or `this`.
         * @pre This node must not currently be on any list (`m_pPrev == this && m_pNext == this`).
         */
        inline void InsertBefore(Node* pNextNode)
        {
            QRE_ASSERT(pNextNode != nullptr);
            QRE_ASSERT(pNextNode != this);
            QRE_ASSERT(m_pPrev == this && m_pNext == this); // Make sure this node is not currently on a list.

            pNextNode->m_pPrev->m_pNext = this;
            m_pPrev = pNextNode->m_pPrev;
            pNextNode->m_pPrev = this;
            m_pNext = pNextNode;
        }

        /**
         * @brief Inserts this node immediately after `pPrevNode`.
         *
         * @param pPrevNode The node after which to insert. Must not be `nullptr` or `this`.
         * @pre This node must not currently be on any list (`m_pPrev == this && m_pNext == this`).
         */
        inline void InsertAfter(Node* pPrevNode)
        {
            QRE_ASSERT(pPrevNode != nullptr);
            QRE_ASSERT(pPrevNode != this);
            QRE_ASSERT(m_pPrev == this && m_pNext == this); // Make sure this node is not currently on a list.

            pPrevNode->m_pNext->m_pPrev = this;
            m_pNext = pPrevNode->m_pNext;
            pPrevNode->m_pNext = this;
            m_pPrev = pPrevNode;
        }

    private:
        Node* m_pPrev;
        Node* m_pNext;
    };

    inline IntrusiveList() = default;
    inline IntrusiveList(IntrusiveList&& other) = default;

    inline IntrusiveList& operator=(IntrusiveList&& other) noexcept
    {
        QRE_ASSERT(IsEmpty()); // Don't move into a non-empty list as it would orphan the old list.
        m_head = std::move(other.m_head);
        return *this;
    }

    /**
     * @brief Inserts `newNode` at the front of the list.
     * @param newNode Node to insert. Must not currently be on any list.
     */
    inline void PushFront(Node* newNode) { newNode->InsertBefore(m_head.Next()); }

    /**
     * @brief Inserts `newNode` at the back of the list.
     * @param newNode Node to insert. Must not currently be on any list.
     */
    inline void PushBack(Node* newNode) { newNode->InsertAfter(m_head.Prev()); }

    /**
     * @brief Removes and returns the first node, or `nullptr` if the list is empty.
     */
    inline Node* PopFront()
    {
        Node* pNode = nullptr;

        if (!IsEmpty())
        {
            pNode = Begin();
            pNode->Remove();
        }

        return pNode;
    }

    /**
     * @brief Removes and returns the last node, or `nullptr` if the list is empty.
     */
    inline Node* PopBack()
    {
        Node* pNode = nullptr;

        if (!IsEmpty())
        {
            pNode = RBegin();
            pNode->Remove();
        }

        return pNode;
    }

    /** @brief Returns an iterator to the first node. */
    inline const Node* Begin() const { return m_head.Next(); }

    /** @brief Returns an iterator to the first node. */
    inline Node* Begin() { return m_head.Next(); }

    /** @brief Returns the sentinel node (one-past-the-last). Compare against this to detect end-of-list. */
    inline const Node* End() const { return &m_head; }

    /** @brief Returns the sentinel node (one-past-the-last). Compare against this to detect end-of-list. */
    inline Node* End() { return &m_head; }

    /** @brief Returns a reverse iterator to the last node. */
    inline const Node* RBegin() const { return m_head.Prev(); }

    /** @brief Returns a reverse iterator to the last node. */
    inline Node* RBegin() { return m_head.Prev(); }

    /** @brief Returns the reverse sentinel (one-before-the-first). Compare against this to detect end-of-reverse-list. */
    inline const Node* REnd() const { return &m_head; }

    /** @brief Returns the reverse sentinel (one-before-the-first). Compare against this to detect end-of-reverse-list. */
    inline Node* REnd() { return &m_head; }

    /** @brief Returns `true` if the list contains no nodes. */
    inline bool IsEmpty() const { return m_head.Next() == &m_head; }

private:
    Node m_head; ///< Sentinel head node. The list is empty when `m_head.Next() == &m_head`.
};

/**
 * @brief Intrusive hash table that does **not** own its entries.
 *
 * Like `IntrusiveList`, the hash table stores the key and collision-chaining pointers inside
 * the entry object itself, reducing allocations and indirections. The trade-off is potential
 * cache pollution when looking up objects.
 *
 * The easiest way to use the table is to derive your class from `Entry`:
 * @code
 *   class Foo : public IntrusiveHashTable<KeyType>::Entry { ... };
 *
 *   IntrusiveHashTable<KeyType> table(allocator);
 *   table.InsertOrReplace(key, new Foo());
 *   Foo* pFoo = static_cast<Foo*>(table.Get(key));
 * @endcode
 *
 * `Get()`, `InsertOrReplace()`, and `Erase()` return `Entry*`; `static_cast` to your type.
 * A virtual destructor is **not** required because the table never calls `delete`.
 *
 * It is acceptable to delete an entry without calling `Erase()` first. This will skew the
 * internal load-factor counter (possibly triggering an unnecessary rehash) but will not
 * corrupt the table.
 *
 * @tparam KeyType  Key type. Must be equality-comparable.
 * @tparam HashType Callable that hashes a `KeyType`. Defaults to `std::hash<KeyType>`.
 */
template <typename KeyType, typename HashType = std::hash<KeyType>>
class IntrusiveHashTable
{
public:
    /**
     * @brief Intrusive hash table entry. Inherit from this type (or add it as a member) to
     *        store objects in an `IntrusiveHashTable`.
     *
     * You do not need to initialise these members yourself; `InsertOrReplace()` sets `key`
     * and manages `bucketList`.
     */
    struct Entry
    {
        KeyType key;                                    ///< Hash table key (set by `InsertOrReplace()`).
        typename IntrusiveList<Entry>::Node bucketList; ///< Intrusive bucket-chain node (managed by the table).
    };

    using BucketList = IntrusiveList<Entry>;
    using BucketListNode = typename BucketList::Node;

    explicit inline IntrusiveHashTable(BumpAllocator& mem_)
        : m_hash()
        , m_objectCount(0)
        , m_bucketCount(0)
        , m_pBuckets(nullptr)
        , m_mem(mem_)
    {
    }

    inline IntrusiveHashTable(IntrusiveHashTable&& other)
        : m_mem(other.m_mem)
    {
        m_objectCount = other.m_objectCount;
        other.m_objectCount = 0;

        m_pBuckets = other.m_pBuckets;
        other.m_pBuckets = nullptr;

        m_bucketCount = other.m_bucketCount;
        other.m_bucketCount = 0;
    }

    inline ~IntrusiveHashTable() { Clear(); }

    /**
     * @brief Inserts `pNewEntry` for `key`, replacing any existing entry with the same key.
     *
     * If a matching entry already exists it is removed from the table and returned so the
     * caller can free it. The table does **not** free the old entry.
     *
     * Automatically doubles the bucket count and rehashes when the load factor exceeds 0.75.
     *
     * @param key       Key to associate with the entry.
     * @param pNewEntry Entry to insert. Must not be `nullptr`.
     * @return The previous entry for `key` (now removed), or `nullptr` if none existed.
     */
    inline Entry* InsertOrReplace(const KeyType& key, Entry* pNewEntry)
    {
        Entry* pExisting = nullptr;

        if (m_bucketCount == 0)
        {
            // First insert. Create some buckets.
            ResizeBuckets(64);
        }

        size_t hash = m_hash(key);
        size_t bucket = hash & (m_bucketCount - 1);
        pNewEntry->key = key;

        // Look for an existing entry.
        for (BucketListNode* pNode = m_pBuckets[bucket].Begin(); pNode != m_pBuckets[bucket].End(); pNode = pNode->Next())
        {
            Entry* pNodeValue = QRE_INTRUSIVE_LIST_NODE_OWNER(pNode, bucketList);
            if (pNodeValue->key == key)
            {
                // Found existing entry. Remove it.
                pExisting = pNodeValue;
                pNode->Remove();
                break;
            }
        }

        if (pExisting == nullptr)
        {
            // No existing entry. Insert.
            if (m_objectCount * 4 > m_bucketCount * 3)
            {
                // Double the bucket count and rehash if we exceed a load factor of 0.75.
                ResizeBuckets(m_bucketCount * 2);
                bucket = hash & (m_bucketCount - 1);
            }

            ++m_objectCount;
        }

        // Add to the front of the bucket list on the assumption that new objects will be accessed sooner.
        m_pBuckets[bucket].PushFront(&pNewEntry->bucketList);
        return pExisting;
    }

    /**
     * @brief Returns the entry for `key`, or `nullptr` if no entry exists.
     *
     * @param key Key to look up.
     * @return Pointer to the matching entry, or `nullptr`.
     */
    inline Entry* Get(const KeyType& key)
    {
        Entry* pValue = nullptr;

        if (m_bucketCount > 0)
        {
            size_t bucket = m_hash(key) & (m_bucketCount - 1);

            for (BucketListNode* pNode = m_pBuckets[bucket].Begin(); pNode != m_pBuckets[bucket].End(); pNode = pNode->Next())
            {
                Entry* pNodeValue = QRE_INTRUSIVE_LIST_NODE_OWNER(pNode, bucketList);
                if (pNodeValue->key == key)
                {
                    pValue = pNodeValue;
                    break;
                }
            }
        }

        return pValue;
    }

    /**
     * @brief Removes the entry for `key` from the table and returns it.
     *
     * The table does **not** free the entry; the caller is responsible for its lifetime.
     *
     * @param key Key to remove.
     * @return The removed entry, or `nullptr` if no entry existed for `key`.
     */
    inline Entry* Erase(const KeyType& key)
    {
        Entry* pValue = Get(key);

        if (pValue != nullptr)
        {
            pValue->bucketList.Remove();
            --m_objectCount;
        }

        return pValue;
    }

    /**
     * @brief Removes all entries from the table and releases the bucket array.
     *
     * Does **not** free the entries themselves.
     */
    inline void Clear() { ResizeBuckets(0); }

private:
    // Grow the buckets array and rehash all entries.
    // newBucketCount must be a power of two so that `hash & (count - 1)` is a fast modulo.
    inline void ResizeBuckets(size_t newBucketCount)
    {
        BucketList* pNewBuckets = nullptr;
        size_t newObjectCount = 0; // recount to guard against objects being destroyed without an Erase call.

        if (newBucketCount > 0)
        {
            QRE_ASSERT((newBucketCount & (newBucketCount - 1)) == 0); // Bucket count must be pow2.

            pNewBuckets = m_mem.NewArray<BucketList>(newBucketCount);

            // rehash table entries.
            for (size_t i = 0; i < m_bucketCount; ++i)
            {
                for (BucketListNode *pNode = m_pBuckets[i].Begin(), *pNext; pNode != m_pBuckets[i].End(); pNode = pNext)
                {
                    Entry* pNodeValue = QRE_INTRUSIVE_LIST_NODE_OWNER(pNode, bucketList);
                    size_t bucket = m_hash(pNodeValue->key) & (newBucketCount - 1);

                    pNext = pNode->Remove();
                    pNewBuckets[bucket].PushBack(pNode);
                    ++newObjectCount;
                }
            }
        }

        m_objectCount = newObjectCount;
        m_bucketCount = newBucketCount;
        m_pBuckets = pNewBuckets;
    }

    HashType m_hash;
    size_t m_objectCount;
    size_t m_bucketCount;
    BucketList* m_pBuckets;
    BumpAllocator& m_mem;
};

} //namespace qre

#endif //QRE_INTRUSIVE_LIST_H
