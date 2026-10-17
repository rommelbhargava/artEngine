//
//  hash.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

/**
 * @file
 * @brief FNV‑1a hash utilities and lightweight string key.
 *
 * Provides constexpr 32‑ and 64‑bit FNV‑1a hash functions for hashing arbitrary
 * data, as well as a @c string_key type that can be used as a zero‑copy key in
 * associative containers.
 */
#ifndef QRE_HASH_H
#define QRE_HASH_H

#include <qre/common.h>
#include <compare>
#include <cstring>
#include <string>

/**
 * @brief Namespace for QRE public API.
 */
namespace qre
{

// Fowler-Noll-Vo 1A hash, 32- and 64-bit variants.
//
// To hash a single item, call Fnv1a{32|64}(x).
//
// To hash a byte buffer, call Fnv1a{32|64}(buf, bufSize).
//
// To compute a single hash from multiple items, use Fnv1a{32|64}Continue:
//
// hash = Fnv1a{32|64}Init();
// Fnv1a{32|64}Continue(hash, x);
// Fnv1a{32|64}Continue(hash, y);
// Fnv1a{32|64}Continue(hash, z);
// /* etc... */
//
// The recommened way to hash a struct is by specifying all of its members, either in a single call
// or with multiple calls. Hashing the struct as a single item with
// Fnv1a{32|64}Buffer(&myStruct, sizeof(myStruct)) is dangerous because it will include padding
// bytes in the hash. This can lead to undesirable behavior such as a copy of a struct having a
// different hash than the original.
//

[[nodiscard]] constexpr uint32_t Fnv1a32Init()
{
    return 0x811c9dc5u;
}

constexpr void Fnv1a32Continue(uint32_t& hash, const char* s)
{
    for (; *s; ++s)
    {
        hash ^= *reinterpret_cast<const uint8_t*>(s);
        hash *= 0x01000193u;
    }
}

constexpr void Fnv1a32ContinueBuffer(uint32_t& hash, const void* buf, size_t bufSize)
{
    for (size_t i = 0; i < bufSize; ++i)
    {
        hash ^= static_cast<const uint8_t*>(buf)[i];
        hash *= 0x01000193u;
    }
}

template <typename T>
constexpr void Fnv1a32Continue(uint32_t& hash, const T& val)
{
    Fnv1a32ContinueBuffer(hash, &val, sizeof(val));
}

template <typename Type>
[[nodiscard]] constexpr uint32_t Fnv1a32(const Type& val)
{
    uint32_t hash = Fnv1a32Init();
    Fnv1a32Continue(hash, val);
    return hash;
}

[[nodiscard]] constexpr uint32_t Fnv1a32Buffer(const void* buf, size_t bufSize)
{
    uint32_t hash = Fnv1a32Init();
    Fnv1a32ContinueBuffer(hash, buf, bufSize);
    return hash;
}

[[nodiscard]] constexpr uint64_t Fnv1a64Init()
{
    return 0xcbf29ce484222325ull;
}

constexpr void Fnv1a64Continue(uint64_t& hash, const char* s)
{
    for (; *s; ++s)
    {
        hash ^= *reinterpret_cast<const uint8_t*>(s);
        hash *= 0x00000100000001b3ull;
    }
}

constexpr void Fnv1a64ContinueBuffer(uint64_t& hash, const void* buf, size_t bufSize)
{
    for (size_t i = 0; i < bufSize; ++i)
    {
        hash ^= static_cast<const uint8_t*>(buf)[i];
        hash *= 0x00000100000001b3ull;
    }
}

template <typename T>
constexpr void Fnv1a64Continue(uint64_t& hash, const T& val)
{
    Fnv1a64ContinueBuffer(hash, &val, sizeof(val));
}

template <typename Type>
[[nodiscard]] constexpr uint64_t Fnv1a64(const Type& val)
{
    uint64_t hash = Fnv1a64Init();
    Fnv1a64Continue(hash, val);
    return hash;
}

[[nodiscard]] constexpr uint64_t Fnv1a64Buffer(const void* buf, size_t bufSize)
{
    uint64_t hash = Fnv1a64Init();
    Fnv1a64ContinueBuffer(hash, buf, bufSize);
    return hash;
}

/**
 * @brief Functor for hashing arbitrary types using FNV‑1a 64‑bit.
 *
 * @tparam T Type to hash. The type must be trivially copyable.
 *
 * @note The hash is computed by treating the object as a raw byte buffer,
 * which may include padding bytes. Use with care.
 */
template <typename T>
struct Fnv1aHash
{
    [[nodiscard]] constexpr size_t operator()(const T& param) const { return Fnv1a64Buffer(&param, sizeof(param)); }
};

template <>
struct Fnv1aHash<const char*>
{
    [[nodiscard]] constexpr size_t operator()(const char* param) const { return Fnv1a64(param); }
};

// A key for use with associative containers keyed on strings that does not make a copy of the string data.
// e.g.: std::unordered_map<qre::string_key, int>.
// Works just like using a std::string as a key, but stores a pointer to the string data instead.
// This means that the string that was used to insert into the container must live at least as long as the container.
// Works well for using string literals as key values.
//
// The obvious approach of using a const char* as a key does not work since the STL associative containers check
// equality by address, not by looking at the contents of the string.
// std::string_view is also sub-optimal, because its constructor calls strlen.
//
// Using string_key ensures the correctness* with minimal O(n) string operations.
// (*Assuming the lifetime restrictions are met.)
//
/**
 * @brief Lightweight non‑owning string key.
 *
 * Stores a pointer to a C‑string without copying the data. The pointed‑to string
 * must outlive the @c string_key instance. Equality and ordering are based on
 * @c strcmp, making it suitable for use as a key in hash tables or ordered
 * containers.
 */
struct string_key
{
    const char* key;

    constexpr string_key()
        : key(nullptr)
    {
    }

    constexpr string_key(const char* s)
        : key(s)
    {
    }

    string_key(const std::string& s)
        : key(s.c_str())
    {
    }

    constexpr string_key(const string_key&) = default;
    constexpr string_key(string_key&&) = default;

    constexpr string_key& operator=(const string_key&) = default;
    constexpr string_key& operator=(string_key&&) = default;

    bool operator==(const string_key& s) const { return strcmp(key, s.key) == 0; }

    auto operator<=>(const string_key& s) const { return strcmp(key, s.key) <=> 0; }
};

} //namespace qre

namespace std
{
template <>
struct hash<qre::string_key>
{
    constexpr size_t operator()(qre::string_key k) const { return qre::Fnv1a64(k.key); }
};
} //namespace std

#endif
