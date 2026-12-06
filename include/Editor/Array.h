// Array.h - a fixed-size array with an STL face (Loki h3maped).
// The instantiations are linkonce bodies owned by the first object that
// uses them (TArray<TCreatureStack, 7> in Army.cpp, TArray<int, 7> in
// BlackBox.cpp, the TCell grids in GameMap.cpp). The
// accessors carry empty exception specifications (`__check_eh_spec` in
// every begin/end/operator[]/size). The comparison is a member template
// over the other array's element type (`__eq__H1Zi_Ct6TArray2ZiUi7...`).
// The header's file name and the element member's name are not proven:
// no assert in the class survives.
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

    // Windows' array is its first element, a member, followed by storage
    // for the rest, which the class constructs and destroys itself.
    // h3maped proves it in every constructor and destructor: the cell
    // segment's default constructor (0x43900a) constructs element 0 and
    // only then registers its unwind (~T on this), placement-news elements
    // 1..N-1 in a null-checked loop (placement delete on unwind), and its
    // destructor (0x439067) destroys N-1..1 in reverse before the member
    // element 0; the fill (player bookkeeping 0x438696, the resource
    // dialog 0x4b34a0) and the copy (TTimedEvent 0x417060) store element 0
    // first, then loop; a POD array's destructor (0x438787) leaves the
    // dead `end()` of its emptied loop. Loki's port assigns into a plain
    // array.
    // The constructors and the destructor are defined after the class.
    // VC6 compiles such out-of-class template members in a later batch than
    // the in-class ones, after basic_string::_Tidy: the quest messages'
    // default constructor (0x49713e) then sees a nothrow element and drops
    // its EH frame, as retail's does (GameMap's bitset<8>::_Xran likewise
    // loses its frame). Defined in the class, they are compiled first and
    // keep frames retail lacks.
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

// The POD arrays' destructors run only from unwind funclets. The cursor is
// declared ahead of its loop: a for-init declaration costs the inliner
// five tuples more, and TGameMap::_TImpl::_readHeroSettings (h3maped
// 0x426a65) keeps ~TArtifactContainer a call only with the cheaper body
// (its nested ~TArray<TArtifact, 19> then expands and the /O1 veto reverts
// the container's destructor; 89.64 -> 91.44). Every other function of
// the 110 map editor and 19 campaign editor units that include this
// header keeps its bytes with either form (2026-12-06).
template<class T, unsigned int N>
// VA instance: TArray<int, 15>::~TArray
VA(0x00406558, 0xa)
// VA instance: TArray<unsigned int, 9>::~TArray
VA(0x00438787, 0xa)
// VA instance: TArray<unsigned int, 8>::~TArray
VA(0x0047fee6, 0xa)
// VA instance: TArray<unsigned int, 2>::~TArray
VA(0x0047fef0, 0xa)
// VA instance: TArray<bool, 7>::~TArray
VA(0x0047fefa, 0xa)
// VA instance: TArray<TSecondarySkillsDlg::_TSlot, 8>::~TArray
VA(0x004b5f83, 0xa)
// VA instance: TArray<TTown::TBuildingState, 41>::~TArray
VA(0x004c3590, 0xa)
TArray<T, N>::~TArray()
{
    iterator p = end();
    while (p != begin() + 1) {
        --p;
        p->~T();
    }
}

#endif  /* HOMM3_EDITOR_ARRAY_H */
