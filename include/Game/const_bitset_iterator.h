#ifndef HOMM3_CONST_BITSET_ITERATOR_H
#define HOMM3_CONST_BITSET_ITERATOR_H

#include <bitset>

// Retail 0x44d063..0x44d0bf compares both owner and offset with an end
// iterator, searches through bitset::test, copies the found offset, then
// checks the end again. This is a const traversal twin of bitset_iterator;
// its original source name is unknown. The combination pass is Complete-only.
template<size_t N>
class TConstBitsetIterator {
public:
    TConstBitsetIterator(const std::bitset<N>& bits, size_t position)
        : m_bits(&bits), m_position(position) {}
    bool operator*() const { return (*m_bits)[m_position]; }
    TConstBitsetIterator& operator++()
    {
        ++m_position;
        return *this;
    }
    size_t position() const { return m_position; }
    // The iterator n bits on: a copy, advanced. No native name survives. The
    // map editor's writers end their narrowing copies at begin + n: retail
    // keeps the copy in the frame, stores its position 0 beside a pointer
    // word it never writes and pushes the advanced position from a register
    // (h3maped 0x43b7c7, 0x43b9c9, 0x42418a). An end constructed at its
    // position leaves no such store, as in the readers' widening copies
    // (0x43b2cd), which keep constructed ends. A friend taking a const
    // reference, as the campaign editor's twin, whose cost its caller's
    // budget pins (src/CampaignEditor/Campaign.cpp); the map editor's
    // callers are exact with the member form too.
    friend TConstBitsetIterator operator+(const TConstBitsetIterator& left, size_t n)
    {
        TConstBitsetIterator result = left;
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
// bitset_iterator's do. 0x48f070 subtracts the positions. All three are
// emitted with the algorithms using them, after the increment operator
// at 0x48ea10.
template<size_t N>
inline bool operator==(const TConstBitsetIterator<N>& left,
                       const TConstBitsetIterator<N>& right)
{
    return left.m_bits == right.m_bits && left.m_position == right.m_position;
}

template<size_t N>
inline bool operator!=(const TConstBitsetIterator<N>& left,
                       const TConstBitsetIterator<N>& right)
{
    return !(left == right);
}

template<size_t N>
inline int operator-(const TConstBitsetIterator<N>& left,
                     const TConstBitsetIterator<N>& right)
{
    return left.m_position - right.m_position;
}

// SoD 3.1 /Od 0x48eed0 and 0x48ef10: the range factories the combination
// pass takes its iterators from. The names follow bitset_begin and
// bitset_end; no native declaration survives.
template<size_t N>
inline TConstBitsetIterator<N> bitset_begin(const std::bitset<N>& bits)
{
    return TConstBitsetIterator<N>(bits, 0);
}

template<size_t N>
inline TConstBitsetIterator<N> bitset_end(const std::bitset<N>& bits)
{
    return TConstBitsetIterator<N>(bits, N);
}

// Identity predicate for the set-bit search. Retail tests the returned bool
// at 0x44d077; std::find(..., true) instead emits cmp al,1 / je.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
