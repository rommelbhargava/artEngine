//
//  algorithm.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#ifndef QRE_ALGORITHM_H
#define QRE_ALGORITHM_H

#include <qre/common.h>
#include <compare>

namespace qre
{

/**
 * @brief Performs a binary search over a sorted contiguous range using three-way comparison.
 *
 * Searches the range [`begin`, `end`) for an element that compares equal to `value`.
 * The range must be sorted according to the comparison function, and the iterator
 * type must support random-access arithmetic.
 *
 * @tparam Iterator Random-access iterator type for the searched range.
 * @tparam ValueType Type of the value to search for.
 * @tparam CompareFunction Comparison function object type. The callable must return
 *         a three-way comparison result compatible with `<`, `>`, and `== 0`.
 * @param begin Iterator to the first element in the sorted range.
 * @param end Iterator one past the last element in the sorted range.
 * @param value Value to search for.
 * @param compare Comparison function used to compare a range element against `value`.
 * @return Iterator to the matching element if found; otherwise `end`.
 *
 * @pre The range [`begin`, `end`) is sorted according to `compare`.
 * @pre `Iterator` supports random-access operations used by this algorithm.
 */
template <typename Iterator, typename ValueType, typename CompareFunction = std::compare_three_way>
constexpr Iterator binary_search(Iterator begin, Iterator end, const ValueType& value, CompareFunction compare = CompareFunction())
{
    Iterator left = begin;
    Iterator right = end;
    while (left != right)
    {
        Iterator midpoint = left + (right - left) / 2;

        auto result = compare(*midpoint, value);
        if (result == 0)
        {
            return midpoint;
        }
        else if (result < 0)
        {
            left = ++midpoint;
        }
        else // if(result > 0)
        {
            right = midpoint;
        }
    }

    return end;
}
} // namespace qre

#endif //QRE_ALGORITHM_H
