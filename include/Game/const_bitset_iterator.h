#ifndef HOMM3_CONST_BITSET_ITERATOR_H
#define HOMM3_CONST_BITSET_ITERATOR_H

#include <bitset>

// This is a const traversal twin of bitset_iterator.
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
    // The iterator n bits on: a copy, advanced. The map editor's writers end
    // their narrowing copies at begin + n. An end constructed at its
    // position leaves no such store, as in the readers' widening copies,
    // which keep constructed ends. A friend taking a const reference.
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

// Identity predicate for the set-bit search.
struct TBitIsSet {
    bool operator()(bool value) const { return value; }
};

#endif
