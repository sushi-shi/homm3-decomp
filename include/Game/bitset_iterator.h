#ifndef HOMM3_BITSET_ITERATOR_H
#define HOMM3_BITSET_ITERATOR_H

#include <bitset>
#include <iterator>
#include <stddef.h>

// Treat part of a mask as a writable range. The iterator stores a pointer
// to the mask and a bit index. Dereferencing it gives a bitset reference,
// so std::fill can change one bit at a time.
template <size_t N>
class bitset_iterator_type {
public:
    // What std::iterator_traits reads; libc++'s std::fill needs them.
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef typename std::bitset<N>::reference reference;

    bitset_iterator_type()
        : m_bits(0), m_position(0)
    {
    }

    bitset_iterator_type(std::bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position)
    {
    }

    bitset_iterator_type& operator+=(size_t offset)
    {
        m_position += offset;
        return *this;
    }

    bitset_iterator_type& operator++()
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

// Inequality follows the member functions. Both positions follow from
// free templates. In-class friend definitions emitted them with the
// class instead.
template <size_t N>
inline bitset_iterator_type<N> operator+(const bitset_iterator_type<N>& it, size_t offset)
{
    bitset_iterator_type<N> result = it;
    result += offset;
    return result;
}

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
