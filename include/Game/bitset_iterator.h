#ifndef HOMM3_BITSET_ITERATOR_H
#define HOMM3_BITSET_ITERATOR_H

#include "va.h"

#include <bitset>
#include <stddef.h>

// The PC standard library's bitset has no iterator surface.  The game uses
// this two-word adapter where a run of bits is traversed as a range; its
// pointer/offset layout is also the layout of bitset<N>::reference.
template <size_t N>
class bitset_iterator {
public:
    bitset_iterator()
        : m_bits(0), m_position(0)
    {
    }

    bitset_iterator(std::bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position)
    {
    }

    // Mac GetRandomMonster 0xdff38..0xdff6c advances a zero-offset temporary
    // before copying its result into the fill range. SoD 3.1 /Od 0x563260
    // copies the iterator it is given by reference into a local, advances
    // the copy through this operator+= (0x565e70) and returns it.
    bitset_iterator& operator+=(size_t offset)
    {
        m_position += offset;
        return *this;
    }

    friend bitset_iterator operator+(const bitset_iterator& it, size_t offset)
    {
        bitset_iterator result = it;
        result += offset;
        return result;
    }

    // SoD 3.1 /Od emits each instance's members as constructor, operator+=,
    // operator++, operator* (0x565e30, 0x565e70, 0x565ea0, 0x565ed0 for 145
    // bits; the 128- and 156-bit runs likewise).
    bitset_iterator& operator++()
    {
        ++m_position;
        return *this;
    }

    // Windows retains this dereference body; the Mac caller inlines it.
    // VA instance: bitset_iterator<144>::operator*
    VA(0x0048eb40, 0x14)
    // VA instance: bitset_iterator<145>::operator*
    VA(0x004d4ca0, 0x14)
    typename std::bitset<N>::reference operator*() const
    {
        return (*m_bits)[m_position];
    }

    // Mac GetRandomMonster 0xdffa0 compares owner before position. A
    // symmetric comparison preserves that operation and lets VC6 expand it
    // inside std::fill, as retail does, while retaining operator*'s call.
    // SoD 3.1 /Od 0x4feda0 form: operator!= calls this operator== (0x4ff310,
    // owner then position) and negates it; both are free functions there.
    friend bool operator==(const bitset_iterator& left,
                           const bitset_iterator& right)
    {
        return left.m_bits == right.m_bits && left.m_position == right.m_position;
    }

    friend bool operator!=(const bitset_iterator& left,
                           const bitset_iterator& right)
    {
        return !(left == right);
    }

private:
    std::bitset<N>* m_bits;
    size_t m_position;
};

// SoD 3.1 /Od 0x4fd040 / 0x4fd080 / 0x4fd0c0 form: the range factories
// game::LoadMap's legacy-artifact copy and transform take their iterators
// from (each builds the iterator in a local and returns it). The names are
// inferred; no native declaration survives.
template <size_t N>
inline bitset_iterator<N> bitset_begin(std::bitset<N>& bits)
{
    return bitset_iterator<N>(bits, 0);
}

template <size_t N>
inline bitset_iterator<N> bitset_end(std::bitset<N>& bits)
{
    return bitset_iterator<N>(bits, N);
}

#endif
