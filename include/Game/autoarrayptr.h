// One pointer owns the array. Assignment transfers responsibility for
// delete[] to the destination. The source still sees the same elements.
//
//                          before           after   dst = src
//     src                  owns A            views A
//     dst                  owns B            owns A
//     released storage                       B
//
// If both already point to A, the assignment keeps A alive.
#ifndef HOMM3_AUTOARRAYPTR_H
#define HOMM3_AUTOARRAYPTR_H

#include "fixed_ints.h"

template<class T>
class TAutoArrayPtr {
public:
    typedef T element_type;

    // The destructor has no such specification.
    TAutoArrayPtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}

    TAutoArrayPtr(const TAutoArrayPtr& rhs);

    ~TAutoArrayPtr() { if (_m_bOwns) delete [] _m_ptr; }

    // An empty exception specification, the self-assignment test and
    // release().
    TAutoArrayPtr& operator=(const TAutoArrayPtr& rhs) throw()
    {
        if (this != &rhs) {
            if (_m_ptr != rhs._m_ptr) {
                if (_m_bOwns)
                    delete [] _m_ptr;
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

    T& operator[](i32 index) const throw() { return get()[index]; }

    T* release() const throw() { _m_bOwns = false; return _m_ptr; }

private:
    mutable bool _m_bOwns;
    T* _m_ptr;
};

#endif
