// std::sort may put equal elements in any order, and that order depends on the
// library. With more than 16 elements the library of Visual C++ 6.0 and later
// ones give different orders. originalSort always gives that of Visual C++ 6.0,
// where it can change what the computer players do or what a list shows.
#ifndef HOMM3_ORIGINAL_SORT_H
#define HOMM3_ORIGINAL_SORT_H

#include <algorithm>

template<class Value, class Less>
Value originalSortMedian(const Value& a, const Value& b, const Value& c, Less less)
{
    if (less(a, b))
        return less(b, c) ? b : less(a, c) ? c : a;
    return less(a, c) ? a : less(b, c) ? c : b;
}

// Move the elements below the pivot to the front, and return where the others
// start. Elements equal to the pivot stop both scans and change places too.
template<class Iterator, class Value, class Less>
Iterator originalSortSplit(Iterator first, Iterator last, Value pivot, Less less)
{
    for (;;) {
        while (less(*first, pivot))
            ++first;
        --last;
        while (less(pivot, *last))
            --last;
        if (last <= first)
            return first;
        std::swap(*first, *last);
        ++first;
    }
}

// Put the value between the sorted elements before `hole`, behind its equals.
template<class Iterator, class Value, class Less>
void originalSortInsert(Iterator first, Iterator hole, Value value, Less less)
{
    while (hole != first && less(value, *(hole - 1))) {
        *hole = *(hole - 1);
        --hole;
    }
    *hole = value;
}

// Quicksort down to blocks of 16 elements, then an insertion sort of the whole.
template<class Iterator, class Less>
void originalSortSplitAll(Iterator first, Iterator last, Less less)
{
    while (last - first > 16) {
        Iterator middle = originalSortSplit(
            first, last,
            originalSortMedian(*first, *(first + (last - first) / 2), *(last - 1), less),
            less);
        if (last - middle <= middle - first) {
            originalSortSplitAll(middle, last, less);
            last = middle;
        } else {
            originalSortSplitAll(first, middle, less);
            first = middle;
        }
    }
}

template<class Iterator, class Less>
void originalSort(Iterator first, Iterator last, Less less)
{
    originalSortSplitAll(first, last, less);
    if (first == last)
        return;
    for (Iterator next = first + 1; next != last; ++next)
        originalSortInsert(first, next, *next, less);
}

#endif
