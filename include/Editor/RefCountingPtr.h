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
#ifndef HOMM3_EDITOR_REFCOUNTINGPTR_H
#define HOMM3_EDITOR_REFCOUNTINGPTR_H

#include <stddef.h>

#include <memory>

#include "fixed_ints.h"
#include "exceptions.h"

// The count and the object.
template<class T>
struct TRefCountingWrapper {
    TRefCountingWrapper() : m_refCnt(1) {}
    TRefCountingWrapper(const T& object) : m_refCnt(1), m_object(object) {}

    u32 m_refCnt;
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

        u32 m_refCnt;
        std::auto_ptr<T> m_pObject;
    };

    void _fail()
    {
        throw TAllocationFailure();
    }

    _TWrapper* _m_pWrapper;
};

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

#endif
