#ifndef HOMM3_CONST_BITSET_ITERATOR_H
#define HOMM3_CONST_BITSET_ITERATOR_H

#include <bitset>

// Retail 0x44d063..0x44d0bf compares both owner and offset with an end
// iterator, searches through bitset::test, copies the found offset, then
// checks the end again. This is a const traversal twin of
// bitset_iterator_type. The combination pass is Complete-only.
//
// Evidence: the SoD jumps fit this spelling.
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
    // The iterator n bits on: a copy, advanced. No native name survives.
    // The map editor's copy of this class (include/Editor/BitsetIterator.h)
    // has the evidence for its form.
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

// Identity predicate for the set-bit search. Retail tests the returned bool
// at 0x44d077; std::find(..., true) instead emits cmp al,1 / je.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
