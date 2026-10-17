//
//  align.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_ALIGN_H
#define QRE_ALIGN_H

#include <qre/common.h>

namespace qre
{

/**
 * @brief Rounds a value down to the nearest multiple of the requested alignment.
 *
 * @tparam T Integer-like value type.
 * @param val   Value to round down.
 * @param align Alignment in bytes or units. Must be non-zero.
 * @return The greatest aligned value less than or equal to `val`.
 */
template <typename T>
constexpr T AlignDown(const T& val, size_t align)
{
    return T((val / align) * align);
}

/**
 * @brief Rounds a pointer down to the nearest address satisfying the requested alignment.
 *
 * @tparam T Pointee type.
 * @param val   Pointer to round down.
 * @param align Required alignment in bytes. Must be non-zero.
 * @return The aligned pointer less than or equal to `val`.
 */
template <typename T>
constexpr T* AlignDown(T* val, size_t align)
{
    return reinterpret_cast<T*>(AlignDown(reinterpret_cast<uintptr_t>(val), align));
}

/**
 * @brief Rounds a value up to the nearest multiple of the requested alignment.
 *
 * @tparam T Integer-like value type.
 * @param val   Value to round up.
 * @param align Alignment in bytes or units. Must be non-zero.
 * @return The smallest aligned value greater than or equal to `val`.
 */
template <typename T>
constexpr T AlignUp(const T& val, size_t align)
{
    return AlignDown(T(val + align - 1), align);
}

/**
 * @brief Rounds a pointer up to the nearest address satisfying the requested alignment.
 *
 * @tparam T Pointee type.
 * @param val   Pointer to round up.
 * @param align Required alignment in bytes. Must be non-zero.
 * @return The aligned pointer greater than or equal to `val`.
 */
template <typename T>
constexpr T* AlignUp(T* val, size_t align)
{
    return reinterpret_cast<T*>(AlignDown(reinterpret_cast<uintptr_t>(val) + align - 1, align));
}

/**
 * @brief Returns whether a value already satisfies the requested alignment.
 *
 * @tparam T Integer-like or pointer-like value type.
 * @param val   Value to test.
 * @param align Required alignment in bytes or units. Must be non-zero.
 * @return `true` if `val` is aligned to `align`, otherwise `false`.
 */
template <typename T>
constexpr bool IsAligned(const T& val, size_t align)
{
    return AlignDown(val, align) == val;
}

/**
 * @brief Converts a byte offset from a base address into a typed pointer.
 *
 * @tparam T Destination pointee type.
 * @param base   Base address.
 * @param offset Byte offset from `base`.
 * @return Pointer at `base + offset`.
 *
 * @note The caller is responsible for ensuring the resulting pointer is valid and properly aligned for `T`.
 */
template <typename T>
static constexpr const T* OffsetToPointer(const void* base, size_t offset)
{
    return reinterpret_cast<const T*>(reinterpret_cast<const char*>(base) + offset);
}

/**
 * @brief Converts a mutable byte offset from a base address into a typed pointer.
 *
 * @tparam T Destination pointee type.
 * @param base   Mutable base address.
 * @param offset Byte offset from `base`.
 * @return Pointer at `base + offset`.
 *
 * @note The caller is responsible for ensuring the resulting pointer is valid and properly aligned for `T`.
 */
template <typename T>
static constexpr T* OffsetToPointer(void* base, size_t offset)
{
    return reinterpret_cast<T*>(reinterpret_cast<char*>(base) + offset);
}

/**
 * @brief Returns the byte offset from a base pointer to another pointer.
 *
 * @tparam T1 Base pointer type.
 * @tparam T2 Target pointer type.
 * @param base Base address.
 * @param ptr  Target address.
 * @return Signed byte offset from `base` to `ptr`.
 */
template <typename T1, typename T2>
static constexpr ptrdiff_t PointerToOffset(const T1* base, const T2* ptr)
{
    return reinterpret_cast<const char*>(ptr) - reinterpret_cast<const char*>(base);
}

/**
 * @brief Reserves an aligned byte range within a running packed-layout offset.
 *
 * @param offset In-out running offset in bytes.
 * @param size   Size of the block to reserve in bytes.
 * @param align  Alignment required for the new block in bytes.
 * @return The aligned starting offset for the reserved block.
 *
 * @post `*offset` is advanced past the reserved block, including any required padding.
 */
static constexpr size_t AddToOffset(size_t* offset, size_t size, size_t align)
{
    size_t ret = *offset;
    ret = AlignUp(ret, align);
    *offset = ret + size;
    return ret;
}

/**
 * @brief Reserves space for an aligned array within a running packed-layout offset.
 *
 * @tparam T Array element type.
 * @param offset In-out running offset in bytes.
 * @param count  Number of elements to reserve.
 * @param align  Required alignment in bytes. Defaults to `alignof(T)`.
 * @return The aligned starting offset for the array.
 *
 * @post `*offset` is advanced by `count * sizeof(T)` plus any required padding.
 */
template <typename T>
static constexpr size_t AddArrayToOffset(size_t* offset, size_t count, size_t align = alignof(T))
{
    size_t ret = *offset;
    ret = AlignUp(ret, align);
    *offset = ret + count * sizeof(T);
    return ret;
}

} //namespace qre

#endif //QRE_ALIGN_H
