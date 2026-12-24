#ifndef HOMM3_CONST_BITSET_ITERATOR_H
#define HOMM3_CONST_BITSET_ITERATOR_H

#include <bitset>
#include <iterator>
#include <stddef.h>

#include "fixed_ints.h"

// A combination artifact lists its parts as bits. Searching for the next
// set bit returns the artifact number in the iterator's position.
//
//   position    0 1 2 3 4 5   6
//   mask        . # . . # .   |
//               ^ ^     ^     ^
//             begin     |    end
//                 first next
//
// Two iterators compare equal only within the same mask.
template<size_t N>
class bitset_const_iterator_type {
public:
    // What std::iterator_traits reads; newer libraries' std::find_if asks.
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef bool reference;

    bitset_const_iterator_type(const std::bitset<N>& bits, size_t position)
        : m_bits(&bits), m_position(position) {}
    bool operator*() const { return (*m_bits)[m_position]; }
    bitset_const_iterator_type& operator++()
    {
        ++m_position;
        return *this;
    }
    size_t position() const { return m_position; }

    // Addition advances a copy and leaves the search position alone.
    friend bitset_const_iterator_type operator+(const bitset_const_iterator_type& left, size_t n)
    {
        bitset_const_iterator_type result = left;
        result.m_position += n;
        return result;
    }

    // The free comparison and distance templates read both words
    // directly.
    const std::bitset<N>* m_bits;
    size_t m_position;
};

// All three are emitted with the algorithms using them, after the increment
// operator.
template<size_t N>
inline bool operator==(const bitset_const_iterator_type<N>& left,
                       const bitset_const_iterator_type<N>& right)
{
    return left.m_bits == right.m_bits && left.m_position == right.m_position;
}

template<size_t N>
inline bool operator!=(const bitset_const_iterator_type<N>& left,
                       const bitset_const_iterator_type<N>& right)
{
    return !(left == right);
}

template<size_t N>
inline i32 operator-(const bitset_const_iterator_type<N>& left,
                     const bitset_const_iterator_type<N>& right)
{
    return left.m_position - right.m_position;
}

template<size_t N>
inline bitset_const_iterator_type<N> begin(const std::bitset<N>& bits)
{
    return bitset_const_iterator_type<N>(bits, 0);
}

template<size_t N>
inline bitset_const_iterator_type<N> end(const std::bitset<N>& bits)
{
    return bitset_const_iterator_type<N>(bits, N);
}

// A set bit marks a required part.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
