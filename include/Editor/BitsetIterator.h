// An iterator over a bit set's bits, so the map's readers can copy an
// older edition's shorter mask into the current one with std::copy.
//
// Evidence: h3maped 0x433e3b copies 129 artifact bits; each source bit is
// read through bitset::reference (0x436f00), and each target bit set
// through it.
#ifndef HOMM3_EDITOR_BITSETITERATOR_H
#define HOMM3_EDITOR_BITSETITERATOR_H

#include <bitset>
#include <iterator>

template <size_t N>
class TBitsetIterator {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;

    TBitsetIterator(std::bitset<N>& bits, size_t pos) : _m_pBits(&bits), _m_pos(pos) {}
    // A source range over a const set still reads through bitset::reference.
    //
    // Evidence: h3maped's writer copies its 144 artifact bits that way
    // (0x470324).
    TBitsetIterator(const std::bitset<N>& bits, size_t pos)
        : _m_pBits(const_cast<std::bitset<N>*>(&bits)), _m_pos(pos) {}

    typename std::bitset<N>::reference operator*() const { return (*_m_pBits)[_m_pos]; }
    TBitsetIterator& operator++()
    {
        ++_m_pos;
        return *this;
    }
    TBitsetIterator operator++(int)
    {
        TBitsetIterator result = *this;
        ++_m_pos;
        return result;
    }
    bool operator==(const TBitsetIterator& other) const
    {
        return _m_pBits == other._m_pBits && _m_pos == other._m_pos;
    }
    // Compares the members itself, not through operator==.
    //
    // Evidence: The campaign editor's map header reader (h3ccmped 0x422b70)
    // copies through its copy of the game's iterator instead, whose operator!=
    // is free there.
    bool operator!=(const TBitsetIterator& other) const
    {
        return _m_pBits != other._m_pBits || _m_pos != other._m_pos;
    }
    // The bit's position, for the artifact editor's slot search.
    //
    // Evidence: h3maped 0x40d794.
    size_t getPos() const { return _m_pos; }

private:
    std::bitset<N>* _m_pBits;
    size_t _m_pos;
};

// The iterator over a constant bit set.
//
// Evidence: The map editor's copy of the game's
// bitset_const_iterator_type (include/Game/const_bitset_iterator.h).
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
    // A copy of the iterator, advanced by n bits.
    //
    // Evidence: No native name survives. The map editor's writers end their
    // narrowing copies at begin + n, which keeps the copy in the frame, stores
    // its position 0 beside a pointer word it never writes and pushes the
    // advanced position from a register (h3maped 0x43b7c7, 0x43b9c9,
    // 0x42418a). An end constructed at its position leaves no such store, as
    // in the readers' widening copies (0x43b2cd). A friend taking a const
    // reference, as the campaign editor's twin, whose cost its caller's budget
    // pins (src/CampaignEditor/Campaign.cpp); the map editor's callers are
    // exact with the member form too.
    friend TConstBitsetIterator operator+(const TConstBitsetIterator& left, size_t n)
    {
        TConstBitsetIterator result = left;
        result.m_position += n;
        return result;
    }

    // Evidence: The free comparison and distance templates read both words
    // directly. VC6 rejects the explicit friend specialization syntax.
    const std::bitset<N>* m_bits;
    size_t m_position;
};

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

#endif  /* HOMM3_EDITOR_BITSETITERATOR_H */
