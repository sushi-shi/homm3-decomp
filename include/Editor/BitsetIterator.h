// An iterator over a bit set's bits, so the map's readers can copy an
// older edition's shorter mask into the current one with std::copy.
#ifndef HOMM3_EDITOR_BITSETITERATOR_H
#define HOMM3_EDITOR_BITSETITERATOR_H

#include <bitset>
#include <iterator>

#include "fixed_ints.h"

template <size_t N>
class TBitsetIterator {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef typename std::bitset<N>::reference reference;

    TBitsetIterator(std::bitset<N>& bits, size_t pos) : _m_pBits(&bits), _m_pos(pos) {}
    // A source range over a const set still reads through bitset::reference.
    TBitsetIterator(const std::bitset<N>& bits, size_t pos)
        : _m_pBits(const_cast<std::bitset<N>*>(&bits)), _m_pos(pos) {}

    typename std::bitset<N>::reference operator*() const { return (*_m_pBits)[_m_pos]; }
    TBitsetIterator& operator++()
    {
        ++_m_pos;
        return *this;
    }
    TBitsetIterator operator++(i32)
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
    bool operator!=(const TBitsetIterator& other) const
    {
        return _m_pBits != other._m_pBits || _m_pos != other._m_pos;
    }
    // The bit's position, for the artifact editor's slot search.
    size_t getPos() const { return _m_pos; }

private:
    std::bitset<N>* _m_pBits;
    size_t _m_pos;
};

// The iterator over a constant bit set.
template<size_t N>
class TConstBitsetIterator {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef bool reference;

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
    friend TConstBitsetIterator operator+(const TConstBitsetIterator& left, size_t n)
    {
        TConstBitsetIterator result = left;
        result.m_position += n;
        return result;
    }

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
inline i32 operator-(const TConstBitsetIterator<N>& left,
                     const TConstBitsetIterator<N>& right)
{
    return left.m_position - right.m_position;
}

#endif
