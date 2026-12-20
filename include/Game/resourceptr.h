#ifndef HOMM3_RESOURCEPTR_H
#define HOMM3_RESOURCEPTR_H

#include "va.h"
#include "resourcemanager.h"

class TTextResource;

template<class T>
class TResourcePtr {
public:
    typedef T element_type;

    TResourcePtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}
    // A copy transfers the duty to dispose of the resource.
    // The source still points to it.
    TResourcePtr(const TResourcePtr& rhs) : _m_bOwns(rhs._m_bOwns), _m_ptr(rhs.release()) {}

    ~TResourcePtr()
    {
        if (_m_bOwns && _m_ptr)
            ResourceManager::Dispose(_m_ptr);
    }

    TResourcePtr& operator=(const TResourcePtr& rhs)
    {
        if (this != &rhs) {
            if (_m_ptr != rhs._m_ptr) {
                if (_m_bOwns && _m_ptr)
                    ResourceManager::Dispose(_m_ptr);
                _m_bOwns = rhs._m_bOwns;
            } else if (rhs._m_bOwns)
                _m_bOwns = true;
            _m_ptr = rhs.release();
        }
        return *this;
    }

    T* get() const throw() { return _m_ptr; }

    T& operator*() const throw() { return *get(); }

    T* operator->() const throw() { return get(); }

    // Return the pointer and stop disposing of it on destruction.
    T* release() const throw()
    {
        _m_bOwns = false;
        return _m_ptr;
    }

private:
    mutable bool _m_bOwns;
    T* _m_ptr;
};

#endif
