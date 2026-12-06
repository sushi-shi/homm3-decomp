// RefCountingPtr.h - a copy-on-write handle. The handle points at a wrapper
// that holds the reference count and the owned object. Copies share the
// wrapper; the non-const accessors split a shared wrapper first, the const
// ones never do.
//
// Windows keeps the object inside the wrapper, after the count. The release
// throws the bare TAllocationFailure.
//
// The copy constructor carries an empty exception specification on Windows.
// Without throw() the placement new keeps an EH state, the frameless insert
// may not take it and every _Construct stays a call.
#ifndef HOMM3_EDITOR_REFCOUNTINGPTR_H
#define HOMM3_EDITOR_REFCOUNTINGPTR_H

#include <stddef.h>

#include <memory>

#include "exceptions.h"

// The count and the object. The empty destructor is declared: without it
// ~TRefCountingWrapper<TScenario::_TImpl> stored a state before each auto_ptr
// member.
template<class T>
struct TRefCountingWrapper {
    TRefCountingWrapper() : m_refCnt(1) {}
    TRefCountingWrapper(const T& object) : m_refCnt(1), m_object(object) {}
    ~TRefCountingWrapper() {}

    unsigned int m_refCnt;
    T m_object;
};

template<class T>
class TRefCountingPtr {
public:
    TRefCountingPtr() : _m_pWrapper(new _TWrapper)
    {
        if (_m_pWrapper == NULL)
            _fail();
    }

    TRefCountingPtr(const T& object) : _m_pWrapper(new _TWrapper(object))
    {
        if (_m_pWrapper == NULL)
            _fail();
    }

    TRefCountingPtr(const TRefCountingPtr& other) throw() : _m_pWrapper(other._m_pWrapper)
    {
        ++_m_pWrapper->m_refCnt;
    }

    ~TRefCountingPtr()
    {
        if (--_m_pWrapper->m_refCnt == 0)
            delete _m_pWrapper;
    }

    TRefCountingPtr& operator=(const TRefCountingPtr& other)
    {
        ++other._m_pWrapper->m_refCnt;
        if (--_m_pWrapper->m_refCnt == 0)
            delete _m_pWrapper;
        _m_pWrapper = other._m_pWrapper;
        return *this;
    }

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
void TRefCountingPtr<T>::_split()
{
    _TWrapper* pNewWrapper = new _TWrapper(_m_pWrapper->m_object);
    if (pNewWrapper == NULL)
        _fail();
    --_m_pWrapper->m_refCnt;
    _m_pWrapper = pNewWrapper;
}

// A shared object owned through an auto_ptr: the count and the auto_ptr
// (owner flag, then pointer) share one wrapper, built from an auto_ptr
// passed by value. Copies share the wrapper and the object is never split.
template<class T>
class TRefCountingAutoPtr {
public:
    TRefCountingAutoPtr(std::auto_ptr<T> pObject) : _m_pWrapper(new _TWrapper(pObject))
    {
        if (_m_pWrapper == NULL)
            _fail();
    }

    TRefCountingAutoPtr(const TRefCountingAutoPtr& other) : _m_pWrapper(other._m_pWrapper)
    {
        ++_m_pWrapper->m_refCnt;
    }

    ~TRefCountingAutoPtr()
    {
        if (--_m_pWrapper->m_refCnt == 0)
            delete _m_pWrapper;
    }

    TRefCountingAutoPtr& operator=(const TRefCountingAutoPtr& other)
    {
        ++other._m_pWrapper->m_refCnt;
        if (--_m_pWrapper->m_refCnt == 0)
            delete _m_pWrapper;
        _m_pWrapper = other._m_pWrapper;
        return *this;
    }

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

#endif
