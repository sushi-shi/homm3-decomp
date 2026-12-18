#ifndef HOMM3_BITSET_ITERATOR_H
#define HOMM3_BITSET_ITERATOR_H

#include "va.h"

#include <bitset>
#include <stddef.h>

// The PC standard library's bitset has no iterator surface.  The game uses
// this two-word adapter where a run of bits is traversed as a range; its
// pointer/offset layout is also the layout of bitset<N>::reference.
template <size_t N>
class bitset_iterator_type {
public:
    bitset_iterator_type()
        : m_bits(0), m_position(0)
    {
    }

    bitset_iterator_type(std::bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position)
    {
    }

    // Mac GetRandomMonster 0xdff38..0xdff6c advances a zero-offset temporary
    // before copying its result into the fill range. SoD 3.1 /Od 0x563260
    // copies the iterator it is given by reference into a local, advances
    // the copy through this operator+= (0x565e70) and returns it.
    bitset_iterator_type& operator+=(size_t offset)
    {
        m_position += offset;
        return *this;
    }

    // SoD 3.1 /Od emits each instance's members as constructor, operator+=,
    // operator++, operator* (0x565e30, 0x565e70, 0x565ea0, 0x565ed0 for 145
    // bits; the 128- and 156-bit runs likewise).
    bitset_iterator_type& operator++()
    {
        ++m_position;
        return *this;
    }

    // Windows retains this dereference body; the Mac caller inlines it.
    // VA instance: bitset_iterator_type<144>::operator*
    VA(0x0048eb40, 0x14)
    // VA instance: bitset_iterator_type<145>::operator*
    VA(0x004d4ca0, 0x14)
    typename std::bitset<N>::reference operator*() const
    {
        return (*m_bits)[m_position];
    }

    std::bitset<N>* m_bits;
    size_t m_position;
};

// SoD emits addition between the range factories at 0x563220 and
// 0x5632b0. Inequality follows the member functions at 0x5669e0.
// Both positions follow from free templates. In-class friend definitions
// emitted them with the class instead.
template <size_t N>
inline bitset_iterator_type<N> operator+(const bitset_iterator_type<N>& it, size_t offset)
{
    bitset_iterator_type<N> result = it;
    result += offset;
    return result;
}

// Mac GetRandomMonster 0xdffa0 compares owner before position. A
// symmetric comparison preserves that operation and lets VC6 expand it
// inside std::fill, as retail does, while retaining operator*'s call.
// SoD 3.1 /Od 0x4feda0 form: operator!= calls this operator== (0x4ff310,
// owner then position) and negates it; both are free functions there.
template <size_t N>
inline bool operator==(const bitset_iterator_type<N>& left,
                       const bitset_iterator_type<N>& right)
{
    return left.m_bits == right.m_bits && left.m_position == right.m_position;
}

template <size_t N>
inline bool operator!=(const bitset_iterator_type<N>& left,
                       const bitset_iterator_type<N>& right)
{
    return !(left == right);
}

// SoD 3.1 /Od 0x4fd040 / 0x4fd080 / 0x4fd0c0 form: the range factories
// game::load_map's legacy-artifact copy and transform take their iterators
// from (each builds the iterator in a local and returns it).
//
// Evidence: the SoD jumps fit these spellings.
template <size_t N>
inline bitset_iterator_type<N> begin(std::bitset<N>& bits)
{
    return bitset_iterator_type<N>(bits, 0);
}

template <size_t N>
inline bitset_iterator_type<N> end(std::bitset<N>& bits)
{
    return bitset_iterator_type<N>(bits, N);
}

#endif
