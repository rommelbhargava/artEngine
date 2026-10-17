//
//  type_traits.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <gtest/gtest.h>

#include <qre/memory/BumpAllocator.h>
#include <qre/memory/FreeList.h>
#include <qre/memory/IntrusiveList.h>
#include <qre/memory/ObjectPool.h>
#include <qre/memory/RefCountPtr.h>
#include <qre/memory/RelPtr.h>
#include <qre/memory/StaticQueue.h>
#include <qre/memory/StaticVector.h>
#include <qre/os/threads.h>

#include <type_traits>

// Compile-time enforcement of special-member contracts for public qre types.
//
// These static_asserts fail at build time, not at runtime, so regressions
// surface immediately during CI rather than reaching downstream consumers.
// Update these assertions whenever the intended semantics of a type change.

namespace
{

// -- FreeList -----------------------------------------------------------------
// Two-phase init (default-construct, then Init()). Movable so it can be owned
// by structs or stored in containers. NOT copyable — owns a heap bitmap.
static_assert(std::is_default_constructible_v<qre::FreeList>, "FreeList must be default-constructible (two-phase init pattern)");
static_assert(std::is_move_constructible_v<qre::FreeList>, "FreeList must be move-constructible");
static_assert(std::is_move_assignable_v<qre::FreeList>, "FreeList must be move-assignable");
static_assert(!std::is_copy_constructible_v<qre::FreeList>, "FreeList must not be copy-constructible (owns heap bitmap — double-free risk)");
static_assert(!std::is_copy_assignable_v<qre::FreeList>, "FreeList must not be copy-assignable (owns heap bitmap — double-free risk)");

// -- ObjectPool<T> ------------------------------------------------------------
// External backing store, non-owning. Movable to allow transfer; not copyable.
static_assert(std::is_default_constructible_v<qre::ObjectPool<int>>, "ObjectPool must be default-constructible");
static_assert(std::is_move_constructible_v<qre::ObjectPool<int>>, "ObjectPool must be move-constructible");
static_assert(std::is_move_assignable_v<qre::ObjectPool<int>>, "ObjectPool must be move-assignable");
static_assert(!std::is_copy_constructible_v<qre::ObjectPool<int>>, "ObjectPool must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::ObjectPool<int>>, "ObjectPool must not be copy-assignable");

// -- StaticVector<T, N> -------------------------------------------------------
// Stack-resident vector with full copy and move semantics.
static_assert(std::is_default_constructible_v<qre::StaticVector<int, 8>>, "StaticVector must be default-constructible");
static_assert(std::is_copy_constructible_v<qre::StaticVector<int, 8>>, "StaticVector must be copy-constructible");
static_assert(std::is_copy_assignable_v<qre::StaticVector<int, 8>>, "StaticVector must be copy-assignable");
static_assert(std::is_move_constructible_v<qre::StaticVector<int, 8>>, "StaticVector must be move-constructible");
static_assert(std::is_move_assignable_v<qre::StaticVector<int, 8>>, "StaticVector must be move-assignable");

// -- StaticQueue<T, N> --------------------------------------------------------
// Fixed-capacity ring buffer. NOT copyable or movable (inline storage — no
// pointer to update on move, and copy would silently duplicate live objects).
static_assert(std::is_default_constructible_v<qre::StaticQueue<int, 8>>, "StaticQueue must be default-constructible");
static_assert(!std::is_copy_constructible_v<qre::StaticQueue<int, 8>>, "StaticQueue must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::StaticQueue<int, 8>>, "StaticQueue must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::StaticQueue<int, 8>>, "StaticQueue must not be move-constructible");
static_assert(!std::is_move_assignable_v<qre::StaticQueue<int, 8>>, "StaticQueue must not be move-assignable");

// -- RelPtr<T> ----------------------------------------------------------------
// Relative-offset pointer. Lightweight copyable value type.
static_assert(std::is_default_constructible_v<qre::RelPtr<int>>, "RelPtr must be default-constructible");
static_assert(std::is_copy_constructible_v<qre::RelPtr<int>>, "RelPtr must be copy-constructible");
static_assert(std::is_copy_assignable_v<qre::RelPtr<int>>, "RelPtr must be copy-assignable");

// -- IntrusiveList<T> ---------------------------------------------------------
// Intrusive linked list. Move-only — copying would alias list nodes.
static_assert(std::is_default_constructible_v<qre::IntrusiveList<int>>, "IntrusiveList must be default-constructible");
static_assert(std::is_move_constructible_v<qre::IntrusiveList<int>>, "IntrusiveList must be move-constructible");
static_assert(!std::is_copy_constructible_v<qre::IntrusiveList<int>>, "IntrusiveList must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::IntrusiveList<int>>, "IntrusiveList must not be copy-assignable");

// -- BumpAllocator ------------------------------------------------------------
// Two-phase init. Movable (transfer of backing store); not copyable.
static_assert(std::is_default_constructible_v<qre::BumpAllocator>, "BumpAllocator must be default-constructible (two-phase init pattern)");
static_assert(std::is_move_constructible_v<qre::BumpAllocator>, "BumpAllocator must be move-constructible");
static_assert(std::is_move_assignable_v<qre::BumpAllocator>, "BumpAllocator must be move-assignable");
static_assert(!std::is_copy_constructible_v<qre::BumpAllocator>, "BumpAllocator must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::BumpAllocator>, "BumpAllocator must not be copy-assignable");

// -- MemArena -----------------------------------------------------------------
// RAII scope guard bound to a specific BumpAllocator reference.
// Not constructible without a BumpAllocator; not copyable or movable.
static_assert(!std::is_default_constructible_v<qre::MemArena>, "MemArena must not be default-constructible (requires BumpAllocator&)");
static_assert(!std::is_copy_constructible_v<qre::MemArena>, "MemArena must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::MemArena>, "MemArena must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::MemArena>, "MemArena must not be move-constructible (scope guard — no transfer of ownership)");

// -- RefCounterDelete ---------------------------------------------------------
// Base class for intrusive ref-counted objects.
static_assert(std::is_default_constructible_v<qre::RefCounterDelete>, "RefCounterDelete must be default-constructible");

// -- RefCountPtr<T> -----------------------------------------------------------
// Intrusive smart pointer. Copyable (increments refcount); movable (transfers).
static_assert(std::is_default_constructible_v<qre::RefCountPtr<qre::RefCounterDelete>>, "RefCountPtr must be default-constructible (constructs as null)");
static_assert(std::is_copy_constructible_v<qre::RefCountPtr<qre::RefCounterDelete>>, "RefCountPtr must be copy-constructible (increments refcount)");
static_assert(std::is_move_constructible_v<qre::RefCountPtr<qre::RefCounterDelete>>, "RefCountPtr must be move-constructible (transfers ownership)");

// -- Event --------------------------------------------------------------------
// Two-phase init (Init() must be called before use). Not copyable or movable
// — wraps a platform synchronisation handle that cannot be duplicated.
static_assert(std::is_default_constructible_v<qre::Event>, "Event must be default-constructible (two-phase init pattern)");
static_assert(!std::is_copy_constructible_v<qre::Event>, "Event must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::Event>, "Event must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::Event>, "Event must not be move-constructible (wraps platform handle)");
static_assert(!std::is_move_assignable_v<qre::Event>, "Event must not be move-assignable (wraps platform handle)");

// -- AsyncQueue<T> ------------------------------------------------------------
// Two-phase init. Not copyable or movable — contains a mutex.
static_assert(std::is_default_constructible_v<qre::AsyncQueue<int>>, "AsyncQueue must be default-constructible (two-phase init pattern)");
static_assert(!std::is_copy_constructible_v<qre::AsyncQueue<int>>, "AsyncQueue must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::AsyncQueue<int>>, "AsyncQueue must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::AsyncQueue<int>>, "AsyncQueue must not be move-constructible (contains mutex)");
static_assert(!std::is_move_assignable_v<qre::AsyncQueue<int>>, "AsyncQueue must not be move-assignable (contains mutex)");

// -- ThreadPool ---------------------------------------------------------------
// Two-phase init (Init(numWorkers) called after construction).
// Not copyable or movable — owns worker threads and synchronisation primitives.
static_assert(std::is_default_constructible_v<qre::ThreadPool>, "ThreadPool must be default-constructible (two-phase init pattern)");
static_assert(!std::is_copy_constructible_v<qre::ThreadPool>, "ThreadPool must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::ThreadPool>, "ThreadPool must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::ThreadPool>, "ThreadPool must not be move-constructible");
static_assert(!std::is_move_assignable_v<qre::ThreadPool>, "ThreadPool must not be move-assignable");

// -- JobBatch -----------------------------------------------------------------
// Bound to a specific ThreadPool; not default-constructible, not copyable,
// not movable — holds a reference and an atomic counter in use by workers.
static_assert(!std::is_default_constructible_v<qre::JobBatch>, "JobBatch must not be default-constructible (requires ThreadPool& and JobFn)");
static_assert(!std::is_copy_constructible_v<qre::JobBatch>, "JobBatch must not be copy-constructible");
static_assert(!std::is_copy_assignable_v<qre::JobBatch>, "JobBatch must not be copy-assignable");
static_assert(!std::is_move_constructible_v<qre::JobBatch>, "JobBatch must not be move-constructible");
static_assert(!std::is_move_assignable_v<qre::JobBatch>, "JobBatch must not be move-assignable");

} // namespace

// This test exists solely to make the file show up in the test runner output.
// The real enforcement is done by the static_asserts above at compile time.
TEST(TypeTraits, SpecialMemberContractsCompile)
{
    SUCCEED();
}
