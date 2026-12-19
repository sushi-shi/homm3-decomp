#ifndef HOMM3_RESOURCEPTR_H
#define HOMM3_RESOURCEPTR_H

#include "va.h"
#include "resourcemanager.h"

class TTextResource;

template<class T>
class TResourcePtr {
public:
    typedef T element_type;

    // Evidence: Loki h3maped checks the empty exception specification
    // in the constructor, get, operator-> and release. The assignment
    // and destructor may call Dispose.
    DC_ADDRESS(0x05b284, 0xe)
    DC_LOC(36, 2)
    TResourcePtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}
    // A copy transfers the duty to dispose of the resource.
    // The source still points to it.
    //
    // Evidence: The campaign editor expands this constructor in the
    // region image vector at 0x41b4e0.
    // @dc-declaration-only: 0x57a9
    TResourcePtr(const TResourcePtr& rhs) : _m_bOwns(rhs._m_bOwns), _m_ptr(rhs.release()) {}

    // Evidence: The name table loader calls this during unwinding.
    // VA instance: TResourcePtr<TTextResource>::~TResourcePtr
    VA(0x0041bd90, 0x12)  // anchor-eh 0x627890 for 0x41b500
    DC_ADDRESS(0x05b294, 0x24)
    DC_LOC(44, 4)
    ~TResourcePtr()
    {
        if (_m_bOwns && _m_ptr)
            ResourceManager::Dispose(_m_ptr);
    }

    // If both pointers already name the same resource, retain ownership
    // if either one owned it. Otherwise dispose of the old resource first.
    //
    // Evidence: The map editor keeps this body at 0x499b7e.
    // @dc-declaration-only: 0x57b0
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

    DC_ADDRESS(0x05b2b8, 0x4)
    DC_LOC(68, 1)  // DC stub
    T* get() const throw() { return _m_ptr; }

    // CodeView records the signature. The body and throw() follow operator->.
    // @dc-declaration-only: 0x57b4
    T& operator*() const throw() { return *get(); }

    DC_ADDRESS(0x05b2bc, 0x18)
    DC_LOC(71, 1)
    T* operator->() const throw() { return get(); }

    // Return the pointer and stop disposing of it on destruction.
    // The caller can still read the pointer through get().
    // @dc-declaration-only: 0x57b2
    T* release() const throw()
    {
        _m_bOwns = false;
        return _m_ptr;
    }

private:
    // The ownership flag follows VC6 auto_ptr, as in TAutoArrayPtr.
    // CodeView 0x20 alone leaves bool and unsigned char open.
    mutable bool _m_bOwns;
    T* _m_ptr;
};

#endif
