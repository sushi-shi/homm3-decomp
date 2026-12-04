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
    bool operator*() const { return m_bits->test(m_position); }
    TConstBitsetIterator& operator++()
    {
        ++m_position;
        return *this;
    }
    bool operator!=(const TConstBitsetIterator& other) const
    {
        return m_bits != other.m_bits || m_position != other.m_position;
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
    // budget pins (src/campaign_editor/Campaign.cpp); the map editor's
    // callers are exact with the member form too.
    friend TConstBitsetIterator operator+(const TConstBitsetIterator& left, size_t n)
    {
        TConstBitsetIterator result = left;
        result.m_position += n;
        return result;
    }

private:
    const std::bitset<N>* m_bits;
    size_t m_position;
};

// Identity predicate for the set-bit search. Retail tests the returned bool
// at 0x44d077; std::find(..., true) instead emits cmp al,1 / je.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
