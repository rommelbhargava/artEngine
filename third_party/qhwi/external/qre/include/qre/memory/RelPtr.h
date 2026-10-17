//
//  RelPtr.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_REL_PTR_H
#define QRE_REL_PTR_H

#include <qre/memory/align.h>
#include <limits>

namespace qre
{

/**
 * @brief Position-independent relative pointer.
 *
 * Stores a signed byte offset from the address of `ofs` itself to the target object.
 * Because the offset is relative to the pointer's own location, the data structure is
 * position-independent and can be relocated in memory (e.g. memory-mapped files, shared
 * memory, serialised blobs).
 *
 * Null is represented by `ofs == 0`. This means a `RelPtr` cannot point to itself; an
 * assertion fires if you attempt to do so.
 *
 * @tparam T       Pointed-to type.
 * @tparam OfsType Signed integer type used to store the offset.
 *                 `int32_t` (default) gives a ±2 GiB range.
 *                 Use `int16_t` for compact structures where the range is sufficient.
 *
 * @note `OfsType` must be a signed integer type.
 */
template <typename T, typename OfsType = int32_t>
struct RelPtr
{
    static_assert(std::numeric_limits<OfsType>::is_integer, "RelPtr offset type must be an integer.");

    OfsType ofs; ///< Byte offset from `&ofs` to the target, or 0 for null.

    RelPtr() = default;
    RelPtr(const RelPtr&) = default;

    /**
     * @brief Constructs a `RelPtr` pointing to `p`.
     *
     * @param p Target pointer. May be `nullptr`.
     */
    RelPtr(T* p) { Set(p); }

    /**
     * @brief Copy-assigns from another `RelPtr`.
     */
    RelPtr& operator=(const RelPtr& p)
    {
        Set(p);
        return this;
    }

    /**
     * @brief Assigns from a raw pointer.
     *
     * @param p Target pointer. May be `nullptr`.
     */
    RelPtr& operator=(T* p)
    {
        Set(p);
        return *this;
    }

    /**
     * @brief Sets the pointer to `base + ofsFromBase`.
     *
     * If `base` is `nullptr` (or `ofsFromBase` produces a null address), the pointer is set
     * to null (`ofs = 0`). Otherwise, the target must be aligned to `alignof(T)` and must
     * not be the address of `ofs` itself.
     *
     * @param base        Base address.
     * @param ofsFromBase Byte offset from `base` to the target. Defaults to 0.
     *
     * @pre If non-null, `base + ofsFromBase` must be aligned to `alignof(T)`.
     * @pre The computed target address must not equal `&ofs` (a `RelPtr` cannot point to itself).
     * @pre The offset from `&ofs` to the target must fit in `OfsType`.
     */
    void Set(void* base, size_t ofsFromBase = 0)
    {
        auto ptr = OffsetToPointer<char>(base, ofsFromBase);
        if (ptr)
        {
            QRE_ASSERT(IsAligned(ptr, alignof(T)));

            ptrdiff_t newOfs = PointerToOffset(this, ptr);
            QRE_ASSERT_MSG(newOfs != 0, "Can't assign a RelPtr to itself.");

            ofs = OfsType(newOfs);
            QRE_ASSERT_MSG(ptrdiff_t(ofs) == newOfs, "RelPtr destination out of range.");
        }
        else
        {
            ofs = 0;
        }
    }

    /**
     * @brief Dereferences the relative pointer.
     *
     * @return Pointer to the target object, or `nullptr` if `ofs == 0`.
     */
    T* Get() const { return ofs ? OffsetToPointer<T>(const_cast<RelPtr*>(this), ofs) : nullptr; }

    /**
     * @brief Implicit conversion to a raw pointer.
     */
    operator T*() const { return Get(); }
};

/**
 * @brief A relative pointer paired with an element count, representing a contiguous array.
 *
 * Provides STL-compatible `begin()`, `end()`, `size()`, and `operator[]` accessors.
 * Like `RelPtr`, the structure is position-independent and can be relocated in memory.
 *
 * @tparam T       Element type.
 * @tparam OfsType Signed integer type used by the internal `RelPtr`. Defaults to `int32_t`.
 *
 * @note `sz` must be 0 when `ptr` is null. The `Set()` methods enforce this invariant.
 */
template <typename T, typename OfsType = int32_t>
struct RelArray
{
    RelPtr<T, OfsType> ptr; ///< Relative pointer to the first element.
    uint32_t sz;            ///< Number of elements.

    /**
     * @brief Sets the array to point to `addr` with `newSize` elements.
     *
     * @param addr    Pointer to the first element. May be `nullptr` only if `newSize == 0`.
     * @param newSize Number of elements.
     * @pre `addr != nullptr || newSize == 0`.
     */
    void Set(T* addr, uint32_t newSize)
    {
        ptr = addr;
        sz = newSize;
        QRE_ASSERT_MSG(ptr != nullptr || sz == 0, "Setting RelArray to nullptr with non-zero size.");
    }

    /**
     * @brief Sets the array to `base + ofsFromBase` with `newSize` elements.
     *
     * @param base        Base address.
     * @param ofsFromBase Byte offset from `base` to the first element.
     * @param newSize     Number of elements.
     * @pre The computed address must be non-null if `newSize > 0`.
     */
    void Set(void* base, size_t ofsFromBase, uint32_t newSize)
    {
        ptr.Set(base, ofsFromBase);
        sz = newSize;
        QRE_ASSERT_MSG(ptr != nullptr || sz == 0, "Setting RelArray to nullptr with non-zero size.");
    }

    /**
     * @brief Returns the number of elements.
     */
    size_t size() const { return sz; }

    /**
     * @brief Returns the total size of the array in bytes.
     */
    size_t size_bytes() const { return sz * sizeof(T); }

    /**
     * @brief Returns a pointer to the first element.
     */
    T* begin() const { return ptr; }

    /**
     * @brief Returns a pointer one past the last element.
     */
    T* end() const { return begin() + sz; }

    /**
     * @brief Returns a pointer to the first element (STL-compatible alias for `begin()`).
     */
    T* data() const { return begin(); }

    /**
     * @brief Returns a reference to the element at `idx`.
     *
     * @param idx Zero-based element index. Must be in `[0, size())`.
     * @pre `idx < sz`.
     */
    T& operator[](size_t idx) const
    {
        QRE_ASSERT_MSG(idx < size_t(sz), "RelArray index out of bounds.");
        return begin()[idx];
    }
};

} //namespace qre

#endif //QRE_REL_PTR_H