// A fixed-size array with an STL face: begin, end, size, the subscript and
// a comparison with an array of another element type.
#ifndef HOMM3_EDITOR_ARRAY_H
#define HOMM3_EDITOR_ARRAY_H

#include <algorithm>
#include <new>

#include "va.h"

template<class T, unsigned int N>
class TArray {
public:
    typedef T value_type;
    typedef T* iterator;
    typedef const T* const_iterator;
    typedef T& reference;
    typedef const T& const_reference;
    typedef unsigned int size_type;

    // The array is its first element, a member, followed by raw storage for
    // the rest, which the class constructs and destroys itself.
    TArray();
    explicit TArray(const T& value);
    TArray(const TArray& other);
    ~TArray();

    TArray& operator=(const TArray& other)
    {
        if (this != &other)
            copy(other.begin(), other.end(), begin());
        return *this;
    }

    iterator begin() throw() { return &_m_first; }
    const_iterator begin() const throw() { return &_m_first; }
    iterator end() throw() { return begin() + N; }
    const_iterator end() const throw() { return begin() + N; }
    static size_type size() throw() { return N; }

    reference operator[](size_type i) throw() { return begin()[i]; }
    const_reference operator[](size_type i) const throw() { return begin()[i]; }

    template<class U>
    bool operator==(const TArray<U, N>& other) const
    {
        return equal(begin(), end(), other.begin());
    }

private:
    T _m_first;
    // Elements 1..N-1, raw until the constructors build them in place.
    char _m_aRestStorage[(N - 1) * sizeof(T)];
};

template<class T, unsigned int N>
TArray<T, N>::TArray()
{
    for (iterator p = begin() + 1; p != end(); ++p)
        new (p) T;
}

template<class T, unsigned int N>
TArray<T, N>::TArray(const T& value) : _m_first(value)
{
    for (iterator p = begin() + 1; p != end(); ++p)
        new (p) T(value);
}

template<class T, unsigned int N>
TArray<T, N>::TArray(const TArray& other) : _m_first(other._m_first)
{
    const_iterator pSource = other.begin() + 1;
    for (iterator p = begin() + 1; p != end(); ++p)
        new (p) T(*pSource++);
}

template<class T, unsigned int N>
TArray<T, N>::~TArray()
{
    iterator p = end();
    while (p != begin() + 1) {
        --p;
        p->~T();
    }
}

#endif
