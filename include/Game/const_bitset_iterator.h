#ifndef HOMM3_CONST_BITSET_ITERATOR_H
#define HOMM3_CONST_BITSET_ITERATOR_H

#include <bitset>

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
//
// Evidence: Complete 0x44d063..0x44d0bf checks both words, reads with
// bitset::test and copies the found offset. SoD emits the same traversal.
template<size_t N>
class bitset_const_iterator_type {
public:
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
    //
    // Evidence: The map editor has the same operation in BitsetIterator.h.
    friend bitset_const_iterator_type operator+(const bitset_const_iterator_type& left, size_t n)
    {
        bitset_const_iterator_type result = left;
        result.m_position += n;
        return result;
    }

    // The free comparison and distance templates read both words
    // directly. VC6 rejects the explicit friend specialization syntax.
    const std::bitset<N>* m_bits;
    size_t m_position;
};

// SoD 3.1 /Od 0x48f020 and 0x48f1d0: the comparisons are free functions,
// the inequality calling the equality and negating it, as
// bitset_iterator_type's do. 0x48f070 subtracts the positions. All three are
// emitted with the algorithms using them, after the increment operator
// at 0x48ea10.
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
inline int operator-(const bitset_const_iterator_type<N>& left,
                     const bitset_const_iterator_type<N>& right)
{
    return left.m_position - right.m_position;
}

// SoD 3.1 /Od 0x48eed0 and 0x48ef10: the range factories the combination
// pass takes its iterators from.
//
// Evidence: the SoD jumps fit these spellings.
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
//
// Evidence: Complete 0x44d077 tests the returned bool. std::find(..., true)
// would compare it with 1.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
