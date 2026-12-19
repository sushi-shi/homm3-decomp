// A copy-on-write handle. The handle points at a wrapper that holds the
// reference count and the owned object. Copies share the wrapper; the
// non-const accessors split a shared wrapper first, the const ones never
// do. A failed allocation throws TAllocationFailure.
//
//     handle A --+
//                +--> [ count 2 | object ]
//     handle B --+
//
//     after a non-const access through B:
//
//     handle A ----> [ count 1 | object  ]
//     handle B ----> [ count 1 | object' ]    a copy of its own
//
// Evidence: Loki h3maped. The object lies inside the wrapper, after the
// count: TGameMap::TLayer::getCell (h3maped 0x41e82b) reads the layer's
// cell grid handle at wrapper + 8 and the grid itself at that handle's
// wrapper + 4, and the cell lookup (0x42a4d0) reaches each segment at its
// wrapper + 4; Loki's port holds a pointer there instead. The copy
// constructor carries an empty exception specification, which Loki's
// lacks: the vectors' fill inserts (h3maped 0x42ed20, 0x43c702, 0x43c97f)
// expand std::_Construct without an EH frame and call the shared copy
// (0x438eff), and the vectors' copy constructor (0x437abd) and _split
// expand it. Without throw() every _Construct stays a call.
#ifndef HOMM3_EDITOR_REFCOUNTINGPTR_H
#define HOMM3_EDITOR_REFCOUNTINGPTR_H

#include <stddef.h>

#include <memory>

#include "exceptions.h"

// The count and the object.
//
// Evidence: A namespace-scope template rather than Loki's nested _TWrapper:
// VC6 completes a nested class with its enclosing template, and the handle
// is a member of the classes whose implementation it holds, before that
// implementation is complete. The name is not proven. The destructor is
// the compiler's, emitted behind the deleting destructors of the closing
// batch (h3ccmped 0x40ed50 and 0x40ee30 behind ??_GTScenario, h3maped
// 0x436c63..0x436d8f in one block); a declared one came out in the first
// round. Both instances keep their unwind states.
template<class T>
struct TRefCountingWrapper {
    TRefCountingWrapper() : m_refCnt(1) {}
    TRefCountingWrapper(const T& object) : m_refCnt(1), m_object(object) {}

    unsigned int m_refCnt;
    T m_object;
};

template<class T>
class TRefCountingPtr {
public:
    TRefCountingPtr();
    TRefCountingPtr(const T& object);

    TRefCountingPtr(const TRefCountingPtr& other) throw() : _m_pWrapper(other._m_pWrapper)
    {
        ++_m_pWrapper->m_refCnt;
    }

    ~TRefCountingPtr();

    TRefCountingPtr& operator=(const TRefCountingPtr& other);

    T* get()
    {
        if (_m_pWrapper->m_refCnt > 1)
            _split();
        return &_m_pWrapper->m_object;
    }
    const T* get() const { return &_m_pWrapper->m_object; }

    T* operator->() { return get(); }
    const T* operator->() const { return get(); }
    T& operator*() { return *get(); }
    const T& operator*() const { return *get(); }

private:
    typedef TRefCountingWrapper<T> _TWrapper;

    void _fail()
    {
        throw TAllocationFailure();
    }

    void _split();

    _TWrapper* _m_pWrapper;
};

// Evidence: Every member that allocates or releases the wrapper is defined
// out of the class, in declaration order. VC6 writes such members only once
// the in-class rounds of the closing batch are done, class by class: the
// map editor's GameMap object has the constructor, destructor, operator=
// and _split of each instance in one run (h3maped 0x432b58, 0x432bd1,
// 0x432bf1, 0x432c27 for TGameMap's implementation), and the campaign
// editor has the destructor directly ahead of _split (h3ccmped 0x40d420,
// 0x40d450 for TCampaign's implementation, 0x40d5f0, 0x40d620 for
// TScenario's) and operator= among the last instances (0x40ff90). Defined
// in the class they came out in the first rounds.
template <class T>
TRefCountingPtr<T>::TRefCountingPtr() : _m_pWrapper(new _TWrapper)
{
    if (_m_pWrapper == NULL)
        _fail();
}

template <class T>
TRefCountingPtr<T>::TRefCountingPtr(const T& object) : _m_pWrapper(new _TWrapper(object))
{
    if (_m_pWrapper == NULL)
        _fail();
}

template <class T>
TRefCountingPtr<T>::~TRefCountingPtr()
{
    if (--_m_pWrapper->m_refCnt == 0)
        delete _m_pWrapper;
}

template <class T>
TRefCountingPtr<T>& TRefCountingPtr<T>::operator=(const TRefCountingPtr& other)
{
    ++other._m_pWrapper->m_refCnt;
    if (--_m_pWrapper->m_refCnt == 0)
        delete _m_pWrapper;
    _m_pWrapper = other._m_pWrapper;
    return *this;
}

template <class T>
void TRefCountingPtr<T>::_split()
{
    _TWrapper* pNewWrapper = new _TWrapper(_m_pWrapper->m_object);
    if (pNewWrapper == NULL)
        _fail();
    --_m_pWrapper->m_refCnt;
    _m_pWrapper = pNewWrapper;
}

// A shared object owned through an auto_ptr: the count and the auto_ptr
// share one wrapper, built from an auto_ptr passed by value. Copies share
// the wrapper and the object is never split.
//
// Evidence: The name is not proven. The auto_ptr keeps its owner flag,
// then the pointer. The map's condition holders use it (h3maped 0x432ffa,
// 0x43308b); the wrapper constructor 0x4370f4 is the one the layer's object
// links fold with.
template<class T>
class TRefCountingAutoPtr {
public:
    TRefCountingAutoPtr(std::auto_ptr<T> pObject);

    TRefCountingAutoPtr(const TRefCountingAutoPtr& other) : _m_pWrapper(other._m_pWrapper)
    {
        ++_m_pWrapper->m_refCnt;
    }

    ~TRefCountingAutoPtr();

    TRefCountingAutoPtr& operator=(const TRefCountingAutoPtr& other);

    T* get() const { return _m_pWrapper->m_pObject.get(); }

private:
    struct _TWrapper {
        _TWrapper(std::auto_ptr<T> pObject) : m_refCnt(1), m_pObject(pObject) {}

        unsigned int m_refCnt;
        std::auto_ptr<T> m_pObject;
    };

    void _fail()
    {
        throw TAllocationFailure();
    }

    _TWrapper* _m_pWrapper;
};

// Evidence: Defined out of the class like TRefCountingPtr's. h3ccmped has
// the constructor and destructor (0x40e990, 0x40ea60) behind the function
// template instances of the closing batch and the wrapper's deleting
// destructor (0x40ece0) among the compiler's members that follow; h3maped
// has the constructors, destructor and operator= in one run (0x432ffa,
// 0x43308b, 0x43311c, 0x43313c).
template<class T>
TRefCountingAutoPtr<T>::TRefCountingAutoPtr(std::auto_ptr<T> pObject) : _m_pWrapper(new _TWrapper(pObject))
{
    if (_m_pWrapper == NULL)
        _fail();
}

template<class T>
TRefCountingAutoPtr<T>::~TRefCountingAutoPtr()
{
    if (--_m_pWrapper->m_refCnt == 0)
        delete _m_pWrapper;
}

template<class T>
TRefCountingAutoPtr<T>& TRefCountingAutoPtr<T>::operator=(const TRefCountingAutoPtr& other)
{
    ++other._m_pWrapper->m_refCnt;
    if (--_m_pWrapper->m_refCnt == 0)
        delete _m_pWrapper;
    _m_pWrapper = other._m_pWrapper;
    return *this;
}

#endif  /* HOMM3_EDITOR_REFCOUNTINGPTR_H */
