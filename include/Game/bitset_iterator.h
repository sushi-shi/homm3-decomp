#ifndef HOMM3_BITSET_ITERATOR_H
#define HOMM3_BITSET_ITERATOR_H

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

    // By-value addition keeps that lifetime and value semantics.
    friend bitset_iterator operator+(bitset_iterator result, size_t offset)
    {
        result.m_position += offset;
        return result;
    }

    typename std::bitset<N>::reference operator*() const
    {
        return (*m_bits)[m_position];
    }

    bitset_iterator& operator++()
    {
        ++m_position;
        return *this;
    }

    friend bool operator!=(const bitset_iterator& left,
                           const bitset_iterator& right)
    {
        return left.m_bits != right.m_bits || left.m_position != right.m_position;
    }

private:
    std::bitset<N>* m_bits;
    size_t m_position;
};

#endif
