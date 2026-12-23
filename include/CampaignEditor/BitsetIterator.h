// An iterator over the bits of a bit set. The scenario and map header
// readers copy an older edition's shorter mask into the current one through
// it with std::copy.
#ifndef HOMM3_CAMPAIGNEDITOR_BITSETITERATOR_H
#define HOMM3_CAMPAIGNEDITOR_BITSETITERATOR_H

#include <bitset>
#include <iterator>
#include <stddef.h>

template <size_t N>
class bitset_iterator {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef typename std::bitset<N>::reference reference;

    bitset_iterator()
        : m_bits(0), m_position(0)
    {
    }

    bitset_iterator(std::bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position)
    {
    }

    bitset_iterator& operator+=(size_t offset)
    {
        m_position += offset;
        return *this;
    }

    bitset_iterator& operator++()
    {
        ++m_position;
        return *this;
    }

    typename std::bitset<N>::reference operator*() const
    {
        return (*m_bits)[m_position];
    }

    std::bitset<N>* m_bits;
    size_t m_position;
};

template <size_t N>
inline bitset_iterator<N> operator+(const bitset_iterator<N>& it, size_t offset)
{
    bitset_iterator<N> result = it;
    result += offset;
    return result;
}

template <size_t N>
inline bool operator==(const bitset_iterator<N>& left,
                       const bitset_iterator<N>& right)
{
    return left.m_bits == right.m_bits && left.m_position == right.m_position;
}

template <size_t N>
inline bool operator!=(const bitset_iterator<N>& left,
                       const bitset_iterator<N>& right)
{
    return !(left == right);
}

#endif
