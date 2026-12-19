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

#include "va.h"

template<class T>
class TAutoArrayPtr {
public:
    typedef T element_type;

    // Loki h3maped ctor/get/release have empty exception specifications
    // (__check_eh_spec with a zero type list at 0x833fe0a, 0x83401a3,
    // and 0x8340225). The destructor has no such specification.
    DC_ADDRESS(0x05b1f8, 0xe)
    DC_LOC(37, 3)
    TAutoArrayPtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}

    // Evidence: Dreamcast 0x57b9 declares the copy constructor. No body
    // or caller has been identified.
    TAutoArrayPtr(const TAutoArrayPtr& rhs);

    DC_ADDRESS(0x05b208, 0x20)
    DC_LOC(47, 4)
    ~TAutoArrayPtr() { if (_m_bOwns) delete [] _m_ptr; }

    // Loki's h3maped form: an empty exception specification, the
    // self-assignment test and release().
    DC_ADDRESS(0x05b228, 0x58)
    DC_LOC(54, 14)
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

    DC_ADDRESS(0x05b280, 0x4)
    DC_LOC(71, 1)  // DC stub
    T* get() const throw() { return _m_ptr; }

    // CodeView records all three interfaces between get and release.
    // Their bodies and exception specifications follow the other accessors.
    // @dc-declaration-only: 0x57c4
    T& operator*() const throw() { return *get(); }

    // @dc-declaration-only: 0x57c2
    T* operator->() const throw() { return get(); }

    // @dc-declaration-only: 0x57c5
    T& operator[](int index) const throw() { return get()[index]; }

    DC_ADDRESS(0x05b2d4, 0x8)
    DC_LOC(77, 1)
    T* release() const throw() { _m_bOwns = false; return _m_ptr; }

private:
    // Dreamcast CodeView 0x57b7, offsets 0 and 4.
    // CodeView 0x20 permits a lowered bool. The null test, transfer
    // and release follow VC6 auto_ptr's bool _Owns flag.
    mutable bool _m_bOwns;
    T* _m_ptr;
};

#endif
