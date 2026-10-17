//
//  random.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

/**
 * @file
 * @brief Pseudo‑random number generators.
 *
 * Implements two fast PRNGs based on the xoroshiro algorithm: a 64‑bit
 * generator (@c Random64) and a 32‑bit generator (@c Random32). Both provide
 * integer and floating‑point output functions.
 */
#ifndef QRE_RANDOM_H
#define QRE_RANDOM_H

#include <qre/common.h>
#include <float.h>

/**
 * @brief Namespace for QRE math utilities.
 */
namespace qre
{
namespace math
{

// xoroshiro128+ PRNG
/**
 * @brief 64‑bit xoroshiro+ pseudo‑random number generator.
 *
 * Provides fast generation of 64‑bit integers and double‑precision floating‑point
 * values in the range @c [0,1). The generator can be seeded with an arbitrary
 * 64‑bit value.
 */
class Random64
{
public:
    using result_type = uint64_t;

    /**
 * @brief Constructs the generator with an optional seed.
 *
 * @param seed Seed value; if zero, a deterministic sequence is produced.
 */
    explicit Random64(uint64_t seed = 0)
    {
        static const auto splitMix = [](uint64_t x)
        {
            uint64_t z = x + 0x9e3779b97f4a7c15;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
            z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
            return z ^ (z >> 31);
        };

        m_s[0] = splitMix(seed);
        m_s[1] = splitMix(m_s[0]);
    }

    uint64_t operator()() { return Rand(); }

    // Random uint in [0, UINT64_MAX]
    /**
 * @brief Generates a random 64‑bit integer.
 *
 * @return Random value in @c [0, UINT64_MAX].
 */
    uint64_t Rand()
    {
        static const auto rotl = [](uint64_t x, int k) { return (x << k) | (x >> (64 - k)); };

        uint64_t s0 = m_s[0];
        uint64_t s1 = m_s[1];
        uint64_t result = s0 + s1;

        s1 ^= s0;
        m_s[0] = rotl(s0, 24) ^ s1 ^ (s1 << 16);
        m_s[1] = rotl(s1, 37);

        return result;
    }

    // Random double in [0, 1)
    /**
 * @brief Generates a random double in @c [0,1).
 *
 * @return Random double in the half‑open interval @c [0,1).
 */
    double Randf() { return int64_t(Rand() >> (64 - DBL_MANT_DIG)) * (1.0 / (1ull << DBL_MANT_DIG)); }

    /**
 * @brief Minimum possible output value.
 *
 * @return Zero.
 */
    static constexpr uint64_t min() { return 0; }

    /**
 * @brief Maximum possible output value.
 *
 * @return @c UINT64_MAX.
 */
    static constexpr uint64_t max() { return UINT64_MAX; }

private:
    uint64_t m_s[2];
};

// xoroshiro64* PRNG
/**
 * @brief 32‑bit xoroshiro* pseudo‑random number generator.
 *
 * Provides fast generation of 32‑bit integers and single‑precision floating‑point
 * values in the range @c [0,1). The generator can be seeded with an arbitrary
 * 32‑bit value.
 */
class Random32
{
public:
    using result_type = uint32_t;

    /**
 * @brief Constructs the generator with an optional seed.
 *
 * @param seed Seed value; if zero, a deterministic sequence is produced.
 */
    explicit Random32(uint32_t seed = 0)
    {
        static const auto splitMix = [](uint32_t x)
        {
            uint32_t z = x + 0x9e3779b9u;
            z = (z ^ (z >> 15)) * 0x85ebca6bu;
            z = (z ^ (z >> 13)) * 0xc2b2ae35u;
            return z ^ (z >> 16);
        };

        m_s[0] = splitMix(seed);
        m_s[1] = splitMix(m_s[0]);
    }

    uint32_t operator()() { return Rand(); }

    // Random uint in [0, UINT32_MAX]
    /**
 * @brief Generates a random 32‑bit integer.
 *
 * @return Random value in @c [0, UINT32_MAX].
 */
    uint32_t Rand()
    {
        static const auto rotl = [](uint32_t x, int k) { return (x << k) | (x >> (32 - k)); };

        uint32_t s0 = m_s[0];
        uint32_t s1 = m_s[1];
        uint32_t result = s0 * 0x9e3779bbu;

        s1 ^= s0;
        m_s[0] = rotl(s0, 26) ^ s1 ^ (s1 << 9);
        m_s[1] = rotl(s1, 13);

        return result;
    }

    // Random float in [0, 1)
    /**
 * @brief Generates a random float in @c [0,1).
 *
 * @return Random float in the half‑open interval @c [0,1).
 */
    float Randf() { return int32_t(Rand() >> (32 - FLT_MANT_DIG)) * (1.0f / (1u << FLT_MANT_DIG)); }

    /**
 * @brief Minimum possible output value.
 *
 * @return Zero.
 */
    static constexpr uint32_t min() { return 0; }

    /**
 * @brief Maximum possible output value.
 *
 * @return @c UINT32_MAX.
 */
    static constexpr uint32_t max() { return UINT32_MAX; }

private:
    uint32_t m_s[2];
};

} // namespace math
} // namespace qre

#endif //QRE_RANDOM_H
